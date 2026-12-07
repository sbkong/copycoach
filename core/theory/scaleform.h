// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/theory/tuning.h"

#include <cstdint>
#include <vector>

// Routine module 01 "scale": three fingering patterns (user 2026-12-07) over the parent major's pitch set.
// Diagonal covers the fretboard from a 3-note group (7-1-2) and a 4-note group (3-4-5-6) alternating per string;
// vertical is one four-fret position; horizontal is one string. Rules and expected values: docs/spec/routine-spec.md
// section 3.2. Modes are the same pitch set seen from another tonic (section 3.2 rule 1).
namespace cc::theory
{

enum class RootString : std::uint8_t {
    Five = 5,
    Six = 6,
};

enum class ScaleGroup : std::uint8_t {
    Root, // degree 1 of the parent major (drawn with the root token)
    SevenOneTwo, // 3-note group
    ThreeToSix, // 4-note group
};

struct ScaleNote {
    StringFret position;
    int parentDegree; // 1..7 of the parent major scale
    ScaleGroup group;
};

/// Mode numbers 1 = Ionian ... 7 = Locrian. parentMajorOf(Gb, 7) = G.
constexpr int modeCount = 7;
PitchClass parentMajorOf(PitchClass tonic, int mode);

/// Degree label relative to the mode's tonic (section 3.3: labels follow the practised note): Locrian Gb -> Gb = 1.
int modeDegreeOf(int parentDegree, int mode);

/// The full diagonal form of `parentMajor`, ascending in pitch from string 6 to string 1 (21 notes on six strings).
std::vector<ScaleNote> diagonalMajorForm(PitchClass parentMajor, RootString rootOn, const Tuning &tuning);

/// The vertical form (section 3.2 rule 5): the four frets r-1 .. r+2 around the parent major's root fret r on the root
/// string (one finger per fret; r = 0 gives the open position: open strings + frets 1 .. 4), every scale note of
/// every string, strings 6 to 1, ascending in pitch. 15 to 17 notes.
std::vector<ScaleNote> verticalMajorForm(PitchClass parentMajor, RootString rootOn, const Tuning &tuning);

/// The horizontal form (section 3.2 rule 6): every scale note of the root string from fret 0 to horizontalFretLimit.
constexpr int horizontalFretLimit = 22; // the board's last fret (ia.md section 2)
std::vector<ScaleNote> horizontalMajorForm(PitchClass parentMajor, RootString rootOn, const Tuning &tuning);

} // namespace cc::theory
