// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/theory/pickstroke.h"
#include "core/theory/triadcycle.h"
#include "core/theory/tuning.h"

#include <cstdint>
#include <vector>

// Routine module 05 "rudiment": alternate picking across strings, generated. Four shapes (the module's modes): two
// strings with a note count each, three to six strings in a row or skipping, a roll over three strings, and a pedal
// note against a moving string. Rules and
// expected values: docs/features/rudiment.md sections 5 and 15.
namespace cc::theory
{

struct RudimentNote {
    StringFret position{1, 0};
    int parentDegree = 1; // 1..7 of the major scale
    PickStroke stroke = PickStroke::Down;
};

/// One pass of a pattern, in playing order. Strokes alternate strictly and the pass has an even length, so it loops
/// without the strokes slipping (a shape with an odd count of notes is written out twice).
using RudimentPattern = std::vector<RudimentNote>;

/// How the pick travels at a string change: Outside = down on the lower string + up on the higher one (around the
/// pair), Inside = up on the lower + down on the higher (between the pair), Mixed = both kinds occur in the pass.
enum class StringCrossing : std::uint8_t {
    Outside,
    Inside,
    Mixed,
};

constexpr int rudimentMinNotes = 1;
constexpr int rudimentMaxNotes = 4;

/// The order the two strings are played in.
enum class PickingWay : std::uint8_t {
    Up, // the lower string's notes rising, then the higher string's
    Down, // the same notes backwards: the higher string falling, then the lower one
    Both, // up, then back down without repeating the two turning notes
};

struct TwoStringOptions {
    int lowString = 5; // the lower-pitched string, 2 .. stringCount
    int highString = 4; // a higher-pitched one: the neighbour, or one string further (string skipping)
    int lowCount = 1; // notes on the lower string, rudimentMinNotes .. rudimentMaxNotes
    int highCount = 1; // notes on the higher string
    PickingWay way = PickingWay::Up;
    PickStroke start = PickStroke::Down;
};

/// Two strings: the lowest notes of the major scale's vertical 5A position on each string (a string short of notes
/// there continues up the string), in the order of `way`.
RudimentPattern twoStringPattern(PitchClass major, const TwoStringOptions &options, const Tuning &tuning);

constexpr int multiMinStrings = 3;

struct MultiStringOptions {
    int lowString = 6; // the lowest-pitched string of the run
    int highString = 4; // the highest; every string between is played, multiMinStrings or more in all
    int count = 1; // notes on each string, rudimentMinNotes .. rudimentMaxNotes
    bool skip = false; // the order of the strings: one after another, or up two strings and back one
    PickingWay way = PickingWay::Up;
    PickStroke start = PickStroke::Down;
};

/// Three to six strings (user 2026-12-15): the same notes as twoStringPattern takes, `count` on each string. In a
/// row the strings go from the lowest to the highest. Skipping, the pick goes up two strings and back one until the
/// highest has sounded and no string is left out: six strings are 6 4 5 3 4 2 3 1, three are 6 4 5.
RudimentPattern multiStringPattern(PitchClass major, const MultiStringOptions &options, const Tuning &tuning);

struct RollOptions {
    StringSet strings = StringSet::Strings234;
    bool backward = false; // forward = low, middle, high; backward = low, high, middle
    PickStroke start = PickStroke::Down;
};

/// A roll: one note on each of three neighbouring strings, the key's I triad (closed, the routine's own voicing for
/// that string set). Three notes, so the pass is the roll twice with the strokes carried through.
RudimentPattern rollPattern(PitchClass major, const RollOptions &options, const Tuning &tuning);

constexpr int pedalMinMoves = 2;
constexpr int pedalMaxMoves = 4;

struct PedalOptions {
    int lowString = 5;
    int highString = 4;
    bool holdLow = true; // the pedal note is on the lower string; false: on the higher one
    int moves = 2; // moving notes on the other string, pedalMinMoves .. pedalMaxMoves
    PickStroke start = PickStroke::Down;
};

/// A pedal: the held string's lowest position note before each of the other string's notes (pedal, 1, pedal, 2 ...).
RudimentPattern pedalPattern(PitchClass major, const PedalOptions &options, const Tuning &tuning);

/// The kind of string change a pass has, the loop point included: one kind, or Mixed.
StringCrossing crossingOf(const RudimentPattern &pattern);

} // namespace cc::theory
