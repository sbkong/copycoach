// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// docs/features/rudiment.md section 10 completion criteria 1 and 2.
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

std::vector<StringFret> positionsOf(const std::vector<RudimentNote> &pattern)
{
    std::vector<StringFret> positions;
    for (const RudimentNote &note : pattern) {
        positions.push_back(note.position);
    }
    return positions;
}

} // namespace

TEST_CASE("rudiment: C major on strings 5 and 4 gives the position's lowest notes, continued up the string")
{
    const PitchClass c = 0;
    const auto pattern = [&](int notes) {
        return positionsOf(twoStringPattern(c, 5, notes, PickStroke::Down, standardTuning()));
    };
    // rudiment.md section 5 rule 2: B2 | E2, B2 C3 | E2 F3, B2 C3 D5 | E2 F3 G5, B2 C3 D5 E7 | E2 F3 G5 A7
    CHECK(pattern(1) == std::vector<StringFret>{{5, 2}, {4, 2}});
    CHECK(pattern(2) == std::vector<StringFret>{{5, 2}, {5, 3}, {4, 2}, {4, 3}});
    CHECK(pattern(3) == std::vector<StringFret>{{5, 2}, {5, 3}, {5, 5}, {4, 2}, {4, 3}, {4, 5}});
    CHECK(pattern(4) == std::vector<StringFret>{{5, 2}, {5, 3}, {5, 5}, {5, 7}, {4, 2}, {4, 3}, {4, 5}, {4, 7}});
}

TEST_CASE("rudiment: every key, pair, count and start gives scale notes, n per string, frets ascending")
{
    for (PitchClass major = 0; major < 12; ++major) {
        for (int lowString = 2; lowString <= 6; ++lowString) {
            for (int notes = rudimentMinNotes; notes <= rudimentMaxNotes; ++notes) {
                for (const PickStroke start : {PickStroke::Down, PickStroke::Up}) {
                    const auto pattern = twoStringPattern(major, lowString, notes, start, standardTuning());
                    const auto count = static_cast<std::size_t>(notes);
                    REQUIRE(pattern.size() == 2 * count);
                    for (std::size_t i = 0; i < pattern.size(); ++i) {
                        const RudimentNote &note = pattern[i];
                        REQUIRE(note.position.string == (i < count ? lowString : lowString - 1));
                        REQUIRE(inMajorScale(major, standardTuning().pitchClassAt(note.position)));
                        REQUIRE(degreePitchClass(major, note.parentDegree)
                                == standardTuning().pitchClassAt(note.position));
                        REQUIRE(note.stroke == (i % 2 == 0 ? start : opposite(start))); // strict alternation
                        if (i % count != 0) {
                            REQUIRE(note.position.fret > pattern[i - 1].position.fret);
                        }
                    }
                }
            }
        }
    }
}

TEST_CASE("rudiment: an odd count crosses one way only, an even count both ways")
{
    for (const int notes : {1, 3}) {
        CHECK(crossingOf(notes, PickStroke::Down) == StringCrossing::Outside);
        CHECK(crossingOf(notes, PickStroke::Up) == StringCrossing::Inside);
    }
    for (const int notes : {2, 4}) {
        CHECK(crossingOf(notes, PickStroke::Down) == StringCrossing::Mixed);
        CHECK(crossingOf(notes, PickStroke::Up) == StringCrossing::Mixed);
    }
}

TEST_CASE("rudiment: the crossing kind matches the strokes the pattern really has")
{
    // down on the lower string + up on the higher one = outside; the other way round = inside
    const auto kind = [](PickStroke low, PickStroke high) {
        return low == PickStroke::Down && high == PickStroke::Up ? StringCrossing::Outside : StringCrossing::Inside;
    };
    for (int notes = rudimentMinNotes; notes <= rudimentMaxNotes; ++notes) {
        for (const PickStroke start : {PickStroke::Down, PickStroke::Up}) {
            const auto pattern = twoStringPattern(0, 5, notes, start, standardTuning());
            const auto count = static_cast<std::size_t>(notes);
            const StringCrossing up = kind(pattern[count - 1].stroke, pattern[count].stroke);
            const StringCrossing back = kind(pattern.front().stroke, pattern.back().stroke);
            CHECK(crossingOf(notes, start) == (up == back ? up : StringCrossing::Mixed));
        }
    }
}
