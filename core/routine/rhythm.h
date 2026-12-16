// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/model/score.h"
#include "core/theory/pitch.h"
#include "core/theory/tuning.h"

#include <cstdint>
#include <vector>

// Routine module 07 "rhythm" (docs/features/rhythm.md): a pattern of note lengths, rests and ties that the user
// registered, played in the key being practised. The pattern says when; this says which note. The three ways are
// the steps a rhythm method gives a guitarist: on one note, up and down a scale, through the notes of a chord.
namespace cc::routine
{

enum class RhythmVoice : std::uint8_t {
    OneNote, // the key's tonic, every time
    Scale, // the major scale in one position, up from the tonic and back
    ChordTone, // the I chord's 1 3 5 7 in that position, up and back
};

/// The positions a voice walks, low to high, starting on the tonic: the major scale's vertical position with its
/// root on string 5, the notes below that root left out.
std::vector<theory::StringFret> rhythmLine(theory::PitchClass major, RhythmVoice voice, const theory::Tuning &tuning);

/// The pattern with a note on every beat that sounds: the voice's line, one step a note, turning at either end
/// without repeating the turning note. A beat the one before ties into holds that beat's note. Rests, lengths,
/// ties, staccato and accents are the pattern's own. A score in sections (a page of patterns) starts the line again
/// at every section. The key signature is the major key's; `swing` plays a pair of eighths long-short (the triplet
/// feel), the notation staying as written.
model::Score voicedPattern(const model::Score &pattern,
                           theory::PitchClass major,
                           RhythmVoice voice,
                           bool swing,
                           const theory::Tuning &tuning);

} // namespace cc::routine
