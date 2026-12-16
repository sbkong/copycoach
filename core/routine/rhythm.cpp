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

} // namespace cc::routine
