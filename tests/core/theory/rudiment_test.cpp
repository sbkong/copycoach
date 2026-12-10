// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// docs/features/rudiment.md section 10 (criteria 1 and 2) and section 15 (the shapes added 2026-12-10).
#include "core/theory/chord.h"
#include "core/theory/rudiment.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <vector>

using namespace cc::theory;

namespace
{

const Tuning &standardTuning()
{
    static const Tuning tuning = Tuning::standardSix();
    return tuning;
}

bool inMajorScale(PitchClass major, PitchClass pitchClass)
{
    for (int degree = 1; degree <= degreesPerScale; ++degree) {
        if (degreePitchClass(major, degree) == pitchClass) {
            return true;
        }
    }
    return false;
}

std::vector<StringFret> positionsOf(const RudimentPattern &pattern)
{
    std::vector<StringFret> positions;
    for (const RudimentNote &note : pattern) {
        positions.push_back(note.position);
    }
    return positions;
}

/// What every pattern must hold: scale notes with their degree, strict alternation, an even pass.
void requireSound(const RudimentPattern &pattern, PitchClass major, PickStroke start)
{
    REQUIRE_FALSE(pattern.empty());
    REQUIRE(pattern.size() % 2 == 0);
    for (std::size_t i = 0; i < pattern.size(); ++i) {
        const PitchClass pitchClass = standardTuning().pitchClassAt(pattern[i].position);
        REQUIRE(inMajorScale(major, pitchClass));
        REQUIRE(degreePitchClass(major, pattern[i].parentDegree) == pitchClass);
        REQUIRE(pattern[i].stroke == (i % 2 == 0 ? start : opposite(start)));
    }
}

constexpr PitchClass c = 0;
constexpr std::array<PickStroke, 2> starts{PickStroke::Down, PickStroke::Up};

} // namespace

TEST_CASE("rudiment: C major on strings 5 and 4 gives the position's lowest notes, continued up the string")
{
    const auto pattern = [&](int notes) {
        return positionsOf(twoStringPattern(c, {5, 4, notes, notes}, standardTuning()));
    };
    // rudiment.md section 5 rule 2: B2 | E2, B2 C3 | E2 F3, B2 C3 D5 | E2 F3 G5, B2 C3 D5 E7 | E2 F3 G5 A7
    CHECK(pattern(1) == std::vector<StringFret>{{5, 2}, {4, 2}});
    CHECK(pattern(2) == std::vector<StringFret>{{5, 2}, {5, 3}, {4, 2}, {4, 3}});
    CHECK(pattern(3) == std::vector<StringFret>{{5, 2}, {5, 3}, {5, 5}, {4, 2}, {4, 3}, {4, 5}});
    CHECK(pattern(4) == std::vector<StringFret>{{5, 2}, {5, 3}, {5, 5}, {5, 7}, {4, 2}, {4, 3}, {4, 5}, {4, 7}});
}

TEST_CASE("rudiment: two strings in every key, pair, count pair, way and start stay in the scale and alternate")
{
    for (PitchClass major = 0; major < 12; ++major) {
        for (int low = 2; low <= 6; ++low) {
            for (const int high : {low - 1, low - 2}) { // the neighbour, and one string skipped
                if (high < 1) {
                    continue;
                }
                for (int lowCount = rudimentMinNotes; lowCount <= rudimentMaxNotes; ++lowCount) {
                    for (int highCount = rudimentMinNotes; highCount <= rudimentMaxNotes; ++highCount) {
                        for (const PickingWay way : {PickingWay::Up, PickingWay::Down, PickingWay::Both}) {
                            for (const PickStroke start : starts) {
                                const TwoStringOptions options{low, high, lowCount, highCount, way, start};
                                const RudimentPattern pattern = twoStringPattern(major, options, standardTuning());
                                requireSound(pattern, major, start);
                                for (const RudimentNote &note : pattern) {
                                    REQUIRE((note.position.string == low || note.position.string == high));
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

TEST_CASE("rudiment: the ways and uneven counts order the same notes as the document says")
{
    // 3 + 1 (rudiment.md section 15): B2 C3 D5 | E2
    CHECK(positionsOf(twoStringPattern(c, {5, 4, 3, 1}, standardTuning()))
          == std::vector<StringFret>{{5, 2}, {5, 3}, {5, 5}, {4, 2}});
    // down = the same notes backwards
    CHECK(positionsOf(twoStringPattern(c, {5, 4, 2, 2, PickingWay::Down}, standardTuning()))
          == std::vector<StringFret>{{4, 3}, {4, 2}, {5, 3}, {5, 2}});
    // both = up, then back without repeating the turning notes
    CHECK(positionsOf(twoStringPattern(c, {5, 4, 2, 2, PickingWay::Both}, standardTuning()))
          == std::vector<StringFret>{{5, 2}, {5, 3}, {4, 2}, {4, 3}, {4, 2}, {5, 3}});
    // an odd pass (2 + 1) is written twice so the strokes come round: 6 notes, the 4th starts the second time
    const RudimentPattern odd = twoStringPattern(c, {5, 4, 2, 1}, standardTuning());
    REQUIRE(odd.size() == 6);
    CHECK(odd[3].position == odd[0].position);
    CHECK(odd[3].stroke == opposite(odd[0].stroke));
    // string skipping: strings 6 and 4 of the same position (G3 | E2)
    CHECK(positionsOf(twoStringPattern(c, {6, 4, 1, 1}, standardTuning())) == std::vector<StringFret>{{6, 3}, {4, 2}});
}

TEST_CASE("rudiment: two odd counts cross one way only, anything else both ways; down reverses it")
{
    for (const int low : {1, 3}) {
        for (const int high : {1, 3}) {
            CHECK(crossingOf(twoStringPattern(c, {5, 4, low, high}, standardTuning())) == StringCrossing::Outside);
            CHECK(crossingOf(twoStringPattern(c, {5, 4, low, high, PickingWay::Up, PickStroke::Up}, standardTuning()))
                  == StringCrossing::Inside);
            CHECK(crossingOf(twoStringPattern(c, {5, 4, low, high, PickingWay::Down}, standardTuning()))
                  == StringCrossing::Inside);
        }
    }
    for (const auto &[low, high] : std::vector<std::pair<int, int>>{{2, 2}, {4, 4}, {2, 4}, {2, 1}, {3, 2}, {1, 4}}) {
        for (const PickStroke start : starts) {
            const TwoStringOptions options{5, 4, low, high, PickingWay::Up, start};
            CHECK(crossingOf(twoStringPattern(c, options, standardTuning())) == StringCrossing::Mixed);
        }
    }
    CHECK(crossingOf(twoStringPattern(c, {6, 4, 1, 1}, standardTuning())) == StringCrossing::Outside); // skipping too
}

TEST_CASE("rudiment: a roll is the key's I triad on three neighbouring strings, forward or backward")
{
    for (PitchClass major = 0; major < 12; ++major) {
        for (const StringSet set :
             {StringSet::Strings123, StringSet::Strings234, StringSet::Strings345, StringSet::Strings456}) {
            for (const bool backward : {false, true}) {
                for (const PickStroke start : starts) {
                    const RudimentPattern roll = rollPattern(major, {set, backward, start}, standardTuning());
                    requireSound(roll, major, start);
                    REQUIRE(roll.size() == 6); // three notes, written twice: down up down | up down up
                    REQUIRE(roll[3].position == roll[0].position);
                    const std::array<int, 3> strings{roll[0].position.string,
                                                     roll[1].position.string,
                                                     roll[2].position.string};
                    const int low = strings[0];
                    REQUIRE(strings
                            == (backward ? std::array<int, 3>{low, low - 2, low - 1}
                                         : std::array<int, 3>{low, low - 1, low - 2}));
                    for (std::size_t i = 0; i < 3; ++i) { // a triad: degrees 1, 3 and 5, each once
                        REQUIRE((roll[i].parentDegree == 1 || roll[i].parentDegree == 3 || roll[i].parentDegree == 5));
                    }
                    REQUIRE(roll[0].parentDegree != roll[1].parentDegree);
                    REQUIRE(roll[1].parentDegree != roll[2].parentDegree);
                    REQUIRE(roll[0].parentDegree != roll[2].parentDegree);
                }
            }
        }
    }
}

TEST_CASE("rudiment: a pedal repeats one string's lowest note before each note of the other string")
{
    // C major, strings 5 and 4: B2 held under E2 F3 G5, or E2 held over B2 C3 D5 (rudiment.md section 15)
    CHECK(positionsOf(pedalPattern(c, {5, 4, true, 3}, standardTuning()))
          == std::vector<StringFret>{{5, 2}, {4, 2}, {5, 2}, {4, 3}, {5, 2}, {4, 5}});
    CHECK(positionsOf(pedalPattern(c, {5, 4, false, 3}, standardTuning()))
          == std::vector<StringFret>{{4, 2}, {5, 2}, {4, 2}, {5, 3}, {4, 2}, {5, 5}});
    for (PitchClass major = 0; major < 12; ++major) {
        for (int moves = pedalMinMoves; moves <= pedalMaxMoves; ++moves) {
            for (const PickStroke start : starts) {
                const RudimentPattern pedal = pedalPattern(major, {6, 4, true, moves, start}, standardTuning());
                requireSound(pedal, major, start);
                REQUIRE(pedal.size() == 2 * static_cast<std::size_t>(moves));
            }
        }
    }
    // every note changes string, the pedal always on the same stroke: one kind of crossing
    CHECK(crossingOf(pedalPattern(c, {5, 4, true, 3}, standardTuning())) == StringCrossing::Outside);
    CHECK(crossingOf(pedalPattern(c, {5, 4, false, 3}, standardTuning())) == StringCrossing::Inside);
    CHECK(crossingOf(pedalPattern(c, {5, 4, true, 3, PickStroke::Up}, standardTuning())) == StringCrossing::Inside);
}
