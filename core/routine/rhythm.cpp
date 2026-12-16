// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/routine/rhythm.h"

#include "core/routine/lick.h"
#include "core/theory/scaleform.h"

#include <algorithm>

namespace cc::routine
{

namespace
{

bool inVoice(const theory::ScaleNote &note, RhythmVoice voice)
{
    const int degree = note.parentDegree;
    return voice != RhythmVoice::ChordTone || degree == 1 || degree == 3 || degree == 5 || degree == 7;
}

/// The step of the line the n-th note takes: up to the top, back to the bottom, the turning notes once.
std::size_t lineStep(std::size_t note, std::size_t length)
{
    if (length < 2) {
        return 0;
    }
    const std::size_t period = 2 * (length - 1);
    const std::size_t at = note % period;
    return at < length ? at : period - at;
}

/// The line being walked through a pattern: which step the next note takes, and whether the beat before ties into
/// this one (it then holds that beat's note instead of taking a step).
struct Walk {
    const std::vector<theory::StringFret> *line = nullptr;
    std::size_t sounded = 0; // notes started so far
    bool held = false;

    void voice(model::Beat &beat)
    {
        if (beat.rest || beat.notes.empty()) {
            held = false;
            return;
        }
        const bool ties = beat.notes.front().tieToNext;
        const theory::StringFret position = (*line)[lineStep(held ? sounded - 1 : sounded, line->size())];
        sounded += held ? 0 : 1;
        beat.notes.resize(1); // one voice: a pattern is a line, whatever the file wrote on the beat
        beat.notes.front().string = position.string;
        beat.notes.front().fret = position.fret;
        held = ties;
    }
};

} // namespace

std::vector<theory::StringFret> rhythmLine(theory::PitchClass major, RhythmVoice voice, const theory::Tuning &tuning)
{
    std::vector<theory::ScaleNote> form = theory::verticalMajorForm(major, theory::RootString::Five, tuning);
    std::ranges::sort(form, {}, [&tuning](const theory::ScaleNote &note) {
        return tuning.pitchAt(note.position);
    });
    const auto tonic = std::ranges::find(form, 1, &theory::ScaleNote::parentDegree);
    std::vector<theory::StringFret> line;
    for (auto note = tonic; note != form.end(); ++note) {
        if (inVoice(*note, voice)) {
            line.push_back(note->position);
        }
        if (voice == RhythmVoice::OneNote) {
            break;
        }
    }
    return line;
}

model::Score voicedPattern(const model::Score &pattern,
                           theory::PitchClass major,
                           RhythmVoice voice,
                           RhythmFeel feel,
                           const theory::Tuning &tuning)
{
    model::Score score = pattern;
    const std::vector<theory::StringFret> line = rhythmLine(major, voice, tuning);
    if (score.tracks.empty() || line.empty()) {
        return score;
    }
    score.tracks.front().tuning = tuning;
    score.initialKeySig = model::KeySignature{fifthsOfMajor(major), false};
    const bool written = feel == RhythmFeel::Written;
    if (!written) {
        score.initialSwingRatio = feel == RhythmFeel::Swing ? tripletSwing : model::straightSwing;
    }
    Walk walk{&line};
    std::size_t nextSection = 0;
    for (std::size_t m = 0; m < score.measures.size(); ++m) {
        if (nextSection < score.sections.size() && score.sections[nextSection].startMeasure == m) {
            walk = Walk{&line}; // a page of patterns: each one starts the line again
            ++nextSection;
        }
        model::Measure &measure = score.measures[m];
        measure.keySig.reset();
        if (!written) {
            measure.swingRatio.reset();
        }
        measure.chords.clear(); // a pattern names no harmony
        for (model::Beat &beat : measure.beats) {
            walk.voice(beat);
        }
    }
    return score;
}

namespace
{

/// The bar at `shownStart` of the page goes to the end of what is played: the span before it grows when the bar
/// follows it in the page too, else a new span starts.
void addPlayedBar(PickedPlay &play, std::size_t pageMeasure, model::Tick shownStart, model::Tick length)
{
    const model::Tick playStart = play.spans.empty() ? 0 : play.spans.back().playStart + play.spans.back().length;
    const bool follows = !play.spans.empty() && play.spans.back().shownStart + play.spans.back().length == shownStart;
    if (follows) {
        play.spans.back().length += length;
    } else {
        play.spans.push_back(PlaySpan{playStart, shownStart, length});
    }
    play.measures.push_back(pageMeasure);
}

} // namespace

PickedPlay pickedPlay(const model::Score &page, const std::set<std::string> &picked)
{
    PickedPlay play;
    play.score = page;
    play.score.measures.clear();
    play.score.sections.clear();
    std::size_t next = 0; // the section that starts at or after the bar
    double swing = model::straightSwing;
    for (std::size_t m = 0; m < page.measures.size(); ++m) {
        const bool starts = next < page.sections.size() && page.sections[next].startMeasure == m;
        next += starts ? 1 : 0;
        if (next == 0 || !picked.contains(page.sections[next - 1].letter)) {
            continue;
        }
        if (starts) {
            model::Section section = page.sections[next - 1];
            section.startMeasure = play.score.measures.size();
            play.score.sections.push_back(std::move(section));
        }
        model::Measure measure = page.measures[m];
        const double here = page.swingAt(m);
        measure.swingRatio = play.score.measures.empty() || here == swing ? std::nullopt : std::optional(here);
        play.score.initialSwingRatio = play.score.measures.empty() ? here : play.score.initialSwingRatio;
        swing = here;
        addPlayedBar(play, m, page.measureStartTick(m), model::measureTicks(page.timeSigAt(m)));
        play.score.measures.push_back(std::move(measure));
    }
    return play;
}

PickedPlay blockPlay(const model::Score &score, std::size_t first, std::size_t last)
{
    PickedPlay play;
    if (first > last || last >= score.measures.size()) {
        return play;
    }
    play.score = score;
    play.score.measures.clear();
    play.score.sections.clear();
    play.score.initialTimeSig = score.timeSigAt(first);
    play.score.initialKeySig = score.keySigAt(first);
    play.score.initialTempoBpm = score.tempoAt(first);
    play.score.initialSwingRatio = score.swingAt(first);
    for (std::size_t m = first; m <= last; ++m) {
        model::Measure measure = score.measures[m];
        if (m == first) { // what holds here is the block's start; a change further in stays on its bar
            measure.timeSig.reset();
            measure.keySig.reset();
            measure.tempoBpm.reset();
            measure.swingRatio.reset();
        }
        addPlayedBar(play, m, score.measureStartTick(m), model::measureTicks(score.timeSigAt(m)));
        play.score.measures.push_back(std::move(measure));
    }
    return play;
}

model::Tick shownTickOf(const std::vector<PlaySpan> &spans, model::Tick playTick)
{
    if (spans.empty()) {
        return playTick;
    }
    for (const PlaySpan &span : spans) {
        if (playTick < span.playStart + span.length) {
            return span.shownStart + std::max<model::Tick>(playTick - span.playStart, 0);
        }
    }
    return spans.back().shownStart + spans.back().length;
}

model::Tick playTickOf(const std::vector<PlaySpan> &spans, model::Tick shownTick)
{
    if (spans.empty()) {
        return shownTick;
    }
    const PlaySpan *chosen = nullptr; // the span that holds the tick, else the nearest one after it
    for (const PlaySpan &span : spans) {
        const bool ahead = shownTick < span.shownStart + span.length;
        if (ahead && (chosen == nullptr || span.shownStart < chosen->shownStart)) {
            chosen = &span;
        }
    }
    if (chosen == nullptr) {
        return spans.front().playStart; // past every picked pattern: round to the first
    }
    return chosen->playStart + std::max<model::Tick>(shownTick - chosen->shownStart, 0);
}

} // namespace cc::routine
