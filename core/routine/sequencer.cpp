// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/routine/sequencer.h"

#include <algorithm>
#include <functional>
#include <map>
#include <numeric>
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

/// Tie handling: a note that ties to the next beat extends the open event on its string instead of starting one.
class EventCollector
{
public:
    void
    addBeat(const model::Beat &beat, model::Tick measureStart, std::size_t measureIndex, const theory::Tuning &tuning)
    {
        if (beat.rest) {
            return;
        }
        const model::Tick on = measureStart + beat.tick;
        // staccato: half the written value, the rest silence (a tied note keeps its length: the tie says so)
        const model::Tick length = beat.staccato ? beat.ticks() / 2 : beat.ticks();
        for (const model::Note &note : beat.notes) {
            add(NoteEvent{on,
                          on + (note.tieToNext ? beat.ticks() : length),
                          note.string,
                          note.fret,
                          tuning.pitchAt({note.string, note.fret}),
                          measureIndex,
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
        const model::Tick measureStart = score.measureStartTick(m);
        for (const model::Beat &beat : score.measures[m].beats) {
            collector.addBeat(beat, measureStart, m, score.tracks.at(beat.track).tuning);
        }
    }
    return collector.take();
}

} // namespace cc::routine
