// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/routine/sequencer.h"

#include "core/model/locate.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <numeric>
#include <optional>
#include <utility>

namespace cc::routine
{

namespace
{

using model::BeatSpec;
using model::Dur;
using model::MeasureSpec;

/// Lowest string (largest number) first so an arpeggio climbs in pitch.
Voicing lowToHigh(Voicing voicing)
{
    std::ranges::sort(voicing, std::greater<>{}, &theory::StringFret::string);
    return voicing;
}

/// Beat value when the notes do not fit the measure's beats: halve the beat (quarter -> eighth) once.
Dur arpBeatDur(std::size_t noteCount, const model::TimeSignature &timeSig)
{
    const Dur beat = model::beatDur(timeSig);
    if (std::cmp_less_equal(noteCount, timeSig.count) || beat == Dur::SixtyFourth) {
        return beat;
    }
    return static_cast<Dur>(static_cast<int>(beat) + 1);
}

/// The longest plain or dotted value that fits `ticks` (a whole for 4/4, a dotted half for 3/4 and 6/8).
std::pair<Dur, int> longestValueWithin(model::Tick ticks)
{
    for (int d = 0; d <= static_cast<int>(Dur::SixtyFourth); ++d) {
        const auto dur = static_cast<Dur>(d);
        if (model::durationTicks(dur, 1) <= ticks) {
            return {dur, 1};
        }
        if (model::baseTicks(dur) <= ticks) {
            return {dur, 0};
        }
    }
    return {Dur::SixtyFourth, 0};
}

/// The whole voicing once, written as long as the measure (user 2026-12-02: one strum = one note; four tied
/// quarters sounded right but read wrong). A measure no single value covers (5/4) ties the pieces.
MeasureSpec chordMeasure(const Voicing &voicing, const model::TimeSignature &timeSig)
{
    MeasureSpec measure;
    const Voicing notes = lowToHigh(voicing);
    model::Tick left = model::measureTicks(timeSig);
    while (left > 0) {
        const auto [dur, dots] = longestValueWithin(left);
        left -= model::durationTicks(dur, dots);
        measure.beats.push_back(BeatSpec{dur, notes, left > 0, dots});
    }
    return measure;
}

MeasureSpec arpMeasure(const Voicing &voicing, const model::TimeSignature &timeSig)
{
    MeasureSpec measure;
    const Voicing notes = lowToHigh(voicing);
    const Dur dur = arpBeatDur(notes.size(), timeSig);
    const model::Tick capacity = model::measureTicks(timeSig);
    model::Tick used = 0;
    for (const theory::StringFret &note : notes) {
        if (used + model::baseTicks(dur) > capacity) {
            break; // more notes than even the halved beat holds: drop the rest (one measure per slot, section 1)
        }
        measure.beats.push_back(BeatSpec{dur, {note}, false});
        used += model::baseTicks(dur);
    }
    while (used + model::baseTicks(dur) <= capacity) {
        measure.beats.push_back(BeatSpec{dur, {}, false});
        used += model::baseTicks(dur);
    }
    return measure;
}

/// Where a tick of a measure sounds under a swing ratio: the off-beat eighth of every quarter moves from the middle
/// of the beat to `ratio` of it (2/3: the third note of a triplet). Every other place stays where it is written,
/// so sixteenths and triplets are not bent.
model::Tick swungTick(model::Tick tick, double ratio)
{
    constexpr model::Tick beat = theory::ticksPerQuarter;
    const model::Tick inBeat = tick % beat;
    if (inBeat != beat / 2) {
        return tick;
    }
    return tick - inBeat + static_cast<model::Tick>(std::lround(static_cast<double>(beat) * ratio));
}

/// Swing is a way of playing pairs of eighths inside a quarter-note beat: 6/8 and its kin have none.
double swingOfMeasure(const model::Score &score, std::size_t measure)
{
    return score.timeSigAt(measure).unit == 8 ? model::straightSwing : score.swingAt(measure);
}

/// The measure a beat stands in, and how its eighths are played (straightSwing: as written).
struct MeasurePlace {
    model::Tick start = 0;
    std::size_t index = 0;
    double swing = model::straightSwing;
};

/// Tie handling: a note that ties to the next beat extends the open event on its string instead of starting one.
class EventCollector
{
public:
    void addBeat(const model::Beat &beat, const MeasurePlace &place, const theory::Tuning &tuning)
    {
        if (beat.rest) {
            return;
        }
        const bool swung = place.swing != model::straightSwing && !beat.tuplet; // a tuplet is its own division
        const auto sounding = [&place, swung](model::Tick tick) {
            return place.start + (swung ? swungTick(tick, place.swing) : tick);
        };
        const model::Tick on = sounding(beat.tick);
        const model::Tick whole = sounding(beat.tick + beat.ticks()) - on;
        // staccato: half the value, the rest silence (a tied note keeps its length: the tie says so)
        const model::Tick length = beat.staccato ? whole / 2 : whole;
        for (const model::Note &note : beat.notes) {
            add(NoteEvent{on,
                          on + (note.tieToNext ? whole : length),
                          note.string,
                          note.fret,
                          tuning.pitchAt({note.string, note.fret}),
                          place.index,
                          beat.track},
                note.tieToNext);
        }
    }

    std::vector<NoteEvent> take()
    {
        std::ranges::stable_sort(m_events, {}, &NoteEvent::onTick);
        return std::move(m_events);
    }

private:
    void add(const NoteEvent &event, bool tieToNext)
    {
        const int tieKey = (static_cast<int>(event.track) * 16) + event.string; // keep each track's ties separate
        const auto open = m_openByString.find(tieKey);
        if (open != m_openByString.end()) {
            m_events[open->second].offTick = event.offTick;
            if (!tieToNext) {
                m_openByString.erase(open);
            }
            return;
        }
        m_events.push_back(event);
        if (tieToNext) {
            m_openByString[tieKey] = m_events.size() - 1;
        }
    }

    std::vector<NoteEvent> m_events;
    std::map<int, std::size_t> m_openByString;
};

} // namespace

std::vector<MeasureSpec>
slotMeasures(const std::vector<Voicing> &slots, const model::TimeSignature &timeSig, PlaybackStyle style)
{
    std::vector<MeasureSpec> measures;
    measures.reserve(slots.size());
    for (const Voicing &voicing : slots) {
        measures.push_back(style == PlaybackStyle::Chord ? chordMeasure(voicing, timeSig)
                                                         : arpMeasure(voicing, timeSig));
    }
    return measures;
}

std::vector<MeasureSpec> scaleRunMeasures(const Voicing &ascendingForm, const model::TimeSignature &timeSig)
{
    Voicing run = ascendingForm;
    for (auto it = ascendingForm.rbegin() + 1; it != ascendingForm.rend(); ++it) {
        run.push_back(*it);
    }
    const Dur beat = model::beatDur(timeSig);
    const auto perMeasure = static_cast<std::size_t>(timeSig.count);
    std::vector<MeasureSpec> measures;
    measures.reserve((run.size() + perMeasure - 1) / perMeasure);
    for (std::size_t i = 0; i < run.size(); i += perMeasure) {
        MeasureSpec measure;
        for (std::size_t b = 0; b < perMeasure; ++b) {
            const std::size_t index = i + b;
            const Voicing notes = index < run.size() ? Voicing{run[index]} : Voicing{};
            measure.beats.push_back(BeatSpec{beat, notes, false});
        }
        measures.push_back(measure);
    }
    return measures;
}

model::Dur patternNoteDur(const model::TimeSignature &timeSig)
{
    const bool wholeEighths = model::measureTicks(timeSig) % model::baseTicks(Dur::Eighth) == 0;
    return wholeEighths ? Dur::Eighth : Dur::Sixteenth;
}

std::vector<MeasureSpec> patternMeasures(const Voicing &pattern,
                                         const std::vector<theory::PickStroke> &strokes,
                                         const model::TimeSignature &timeSig)
{
    if (pattern.empty() || strokes.size() != pattern.size()) {
        return {};
    }
    const Dur note = patternNoteDur(timeSig);
    const auto perMeasure = static_cast<std::size_t>(model::measureTicks(timeSig) / model::baseTicks(note));
    const std::size_t total = std::lcm(pattern.size(), perMeasure); // whole passes that end on a bar line
    std::vector<MeasureSpec> measures(total / perMeasure);
    for (std::size_t i = 0; i < total; ++i) {
        const std::size_t at = i % pattern.size();
        BeatSpec beat{note, Voicing{pattern[at]}, false};
        beat.pick = strokes[at];
        measures[i / perMeasure].beats.push_back(beat);
    }
    return measures;
}

std::vector<NoteEvent> noteEvents(const model::Score &score)
{
    EventCollector collector;
    for (std::size_t m = 0; m < score.measures.size(); ++m) {
        const MeasurePlace place{score.measureStartTick(m), m, swingOfMeasure(score, m)};
        for (const model::Beat &beat : score.measures[m].beats) {
            collector.addBeat(beat, place, score.tracks.at(beat.track).tuning);
        }
    }
    return collector.take();
}

namespace
{

/// The bar a tick falls in with that bar's swing; nullopt outside the score or where the bar is straight.
std::optional<MeasurePlace> swungBarAt(const model::Score &score, model::Tick tick)
{
    const std::optional<std::size_t> measure = model::measureAtTick(score, tick);
    if (!measure || swingOfMeasure(score, *measure) == model::straightSwing) {
        return std::nullopt;
    }
    return MeasurePlace{score.measureStartTick(*measure), *measure, swingOfMeasure(score, *measure)};
}

} // namespace

model::Tick soundingTick(const model::Score &score, model::Tick writtenTick)
{
    const std::optional<MeasurePlace> bar = swungBarAt(score, writtenTick);
    return bar ? bar->start + swungTick(writtenTick - bar->start, bar->swing) : writtenTick;
}

model::Tick writtenTick(const model::Score &score, model::Tick soundingTick)
{
    const std::optional<MeasurePlace> bar = swungBarAt(score, soundingTick);
    if (!bar) {
        return soundingTick;
    }
    constexpr model::Tick beat = theory::ticksPerQuarter;
    constexpr model::Tick half = beat / 2;
    const model::Tick inBar = soundingTick - bar->start;
    const model::Tick inBeat = inBar % beat;
    const auto late = static_cast<model::Tick>(std::lround(static_cast<double>(beat) * bar->swing)); // the off-beat
    const model::Tick written = inBeat < late ? inBeat * half / late : half + ((inBeat - late) * half / (beat - late));
    return bar->start + (inBar - inBeat) + written;
}

} // namespace cc::routine
