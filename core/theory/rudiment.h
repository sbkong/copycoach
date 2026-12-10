// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/theory/pickstroke.h"
#include "core/theory/tuning.h"

#include <cstdint>
#include <vector>

// Routine module 05 "rudiment": alternate picking back and forth between two neighbouring strings, generated from
// three choices — the string pair, the notes per string and the first stroke. Rules and expected values:
// docs/features/rudiment.md section 5.
namespace cc::theory
{

struct RudimentNote {
    StringFret position{1, 0};
    int parentDegree = 1; // 1..7 of the major scale
    PickStroke stroke = PickStroke::Down;
};

/// How the pick travels at a string change: Outside = down on the lower string + up on the higher one (around the
/// pair), Inside = up on the lower + down on the higher (between the pair), Mixed = the way up and the way back differ.
enum class StringCrossing : std::uint8_t {
    Outside,
    Inside,
    Mixed,
};

constexpr int rudimentMinNotes = 1;
constexpr int rudimentMaxNotes = 4;

/// One pass of the pattern: `notesPerString` scale notes on `lowString` (the lower-pitched string of the pair, 2 ..
/// stringCount), then as many on the string above it, strokes alternating from `start`. The notes are the lowest ones
/// of the major scale's vertical 5A position on each string; a string short of notes there continues up the string.
/// The pass has an even length, so it loops without the strokes slipping.
std::vector<RudimentNote>
twoStringPattern(PitchClass major, int lowString, int notesPerString, PickStroke start, const Tuning &tuning);

/// Rule 4: an odd count gives one kind of crossing only (down first = outside, up first = inside), an even count both.
StringCrossing crossingOf(int notesPerString, PickStroke start);

} // namespace cc::theory
