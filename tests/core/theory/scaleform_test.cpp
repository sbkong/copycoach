// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// routine-spec.md section 3.6 completion criteria for module 01.
#include "core/theory/chord.h"
#include "core/theory/scaleform.h"
#include "fixtures.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <set>
#include <string>
#include <utility>

using namespace cc::theory;

namespace
{

const Tuning &standardTuning()
{
    static const Tuning tuning = Tuning::standardSix();
    return tuning;
}

PitchClass pitchClassNamed(const char *name)
{
    const auto parsed = parsePitchClass(name);
    REQUIRE(parsed.has_value());
    return parsed.value_or(0);
}

ScaleGroup groupForLetter(const std::string &letter)
{
    if (letter == "R") {
        return ScaleGroup::Root;
    }
    if (letter == "Y") {
        return ScaleGroup::SevenOneTwo;
    }
    return ScaleGroup::ThreeToSix;
}

std::set<std::pair<int, int>> positionsOf(const std::vector<ScaleNote> &notes)
{
    std::set<std::pair<int, int>> out;
    for (const ScaleNote &n : notes) {
        out.insert({n.position.string, n.position.fret});
    }
    return out;
}

/// Fixture form notes are [string, fret, label, group] with group R / Y (7-1-2) / B (3-4-5-6).
std::set<std::pair<int, int>> fixturePositions(const nlohmann::json &form)
{
    std::set<std::pair<int, int>> out;
    for (const auto &note : form["notes"]) {
        out.insert({note[0].get<int>(), note[1].get<int>()});
    }
    return out;
}

} // namespace

TEST_CASE("scale: C major diagonal forms equal the source page (section 3.2 expected values)")
{
    const auto fixture = cc::test::loadRoutineFixture("app-features");
    int matched = 0;
    for (const auto &form : fixture["forms"]) {
        const std::string id = form["id"];
        const RootString rootOn = id == "scale-5a" ? RootString::Five : RootString::Six;
        const auto generated = diagonalMajorForm(0, rootOn, standardTuning());
        INFO(id);
        REQUIRE(generated.size() == 21);
        REQUIRE(positionsOf(generated) == fixturePositions(form));
        for (const auto &note : form["notes"]) {
            const StringFret position{note[0].get<int>(), note[1].get<int>()};
            for (const ScaleNote &n : generated) {
                if (n.position == position) {
                    REQUIRE(n.group == groupForLetter(note[3]));
                }
            }
        }
        ++matched;
    }
    REQUIRE(matched == 2);
}

TEST_CASE("scale: 12 keys x 2 root strings ascend in pitch, cover the scale, alternate 3/4-note groups (criteria 1-2)")
{
    const Tuning &tuning = standardTuning();
    int highestFret = 0;
    for (int key = 0; key < 12; ++key) {
        for (const RootString rootOn : {RootString::Five, RootString::Six}) {
            const auto form = diagonalMajorForm(key, rootOn, tuning);
            INFO("key " << key << " rootOn " << static_cast<int>(rootOn));
            REQUIRE(form.size() == 21);
            Midi previous = -1;
            for (const ScaleNote &n : form) {
                REQUIRE(tuning.pitchAt(n.position) > previous);
                previous = tuning.pitchAt(n.position);
                REQUIRE(tuning.pitchClassAt(n.position) == degreePitchClass(key, n.parentDegree));
                REQUIRE(n.position.fret >= 0);
                highestFret = std::max(highestFret, n.position.fret);
            }
            for (int string = 6; string >= 1; --string) {
                int count = 0;
                for (const ScaleNote &n : form) {
                    count += n.position.string == string ? 1 : 0;
                }
                const bool threeNoteString = (rootOn == RootString::Six) == ((6 - string) % 2 == 0);
                REQUIRE(count == (threeNoteString ? 3 : 4));
            }
        }
    }
    REQUIRE(highestFret
            <= 22); // the form may climb to fret 21 (e.g. Eb/E keys); the fretboard shows 0..22 like the source app
}

TEST_CASE("scale: modes map to a parent major and label degrees from the practised tonic (section 3.2-3.3)")
{
    REQUIRE(parentMajorOf(pitchClassNamed("Gb"), 7) == pitchClassNamed("G")); // Gb Locrian = G major
    REQUIRE(parentMajorOf(pitchClassNamed("D"), 2) == 0); // D Dorian = C major
    REQUIRE(parentMajorOf(5, 1) == 5);
    REQUIRE(modeDegreeOf(7, 7) == 1); // parent degree 7 is the Locrian tonic
    REQUIRE(modeDegreeOf(1, 7) == 2);
    REQUIRE(modeDegreeOf(6, 7) == 7);
    REQUIRE(modeDegreeOf(3, 1) == 3);
}

// User 2026-12-07: the two other fingering patterns (routine-spec.md section 3.2 rules 5-6).
TEST_CASE("scale: the vertical form is one four-fret position and the horizontal form one string")
{
    const Tuning &tuning = standardTuning();
    SECTION("C major examples confirmed by the user")
    {
        const auto fiveA = verticalMajorForm(0, RootString::Five, tuning);
        const std::set<std::pair<int, int>> expectedFiveA{{6, 3},
                                                          {6, 5},
                                                          {5, 2},
                                                          {5, 3},
                                                          {5, 5},
                                                          {4, 2},
                                                          {4, 3},
                                                          {4, 5},
                                                          {3, 2},
                                                          {3, 4},
                                                          {3, 5},
                                                          {2, 3},
                                                          {2, 5},
                                                          {1, 3},
                                                          {1, 5}};
        REQUIRE(positionsOf(fiveA) == expectedFiveA);
        const auto sixE = verticalMajorForm(0, RootString::Six, tuning);
        REQUIRE(sixE.size() == 17);
        REQUIRE(positionsOf(sixE).contains({6, 7}));
        REQUIRE(positionsOf(sixE).contains({1, 10}));
        const auto along = horizontalMajorForm(0, RootString::Six, tuning);
        const std::set<std::pair<int, int>> expectedAlong{{6, 0},
                                                          {6, 1},
                                                          {6, 3},
                                                          {6, 5},
                                                          {6, 7},
                                                          {6, 8},
                                                          {6, 10},
                                                          {6, 12},
                                                          {6, 13},
                                                          {6, 15},
                                                          {6, 17},
                                                          {6, 19},
                                                          {6, 20},
                                                          {6, 22}};
        REQUIRE(positionsOf(along) == expectedAlong);
        REQUIRE(horizontalMajorForm(0, RootString::Five, tuning).size() == 14);
        // E major with the root on the open 6th string: the open position, B once (open B, not G string fret 4)
        const auto open = verticalMajorForm(4, RootString::Six, tuning);
        REQUIRE(open.size() == 17);
        REQUIRE(positionsOf(open).contains({2, 0}));
        REQUIRE_FALSE(positionsOf(open).contains({3, 4}));
        REQUIRE(positionsOf(open).contains({1, 4}));
    }
    SECTION("12 keys x 2 root strings: window, order, open position for a root on fret 0")
    {
        for (int key = 0; key < 12; ++key) {
            for (const RootString rootOn : {RootString::Five, RootString::Six}) {
                INFO("key " << key << " rootOn " << static_cast<int>(rootOn));
                const auto vertical = verticalMajorForm(key, rootOn, tuning);
                REQUIRE(vertical.size() >= 15);
                REQUIRE(vertical.size() <= 17);
                int lowest = 24;
                int highest = 0;
                Midi previous = -1;
                for (const ScaleNote &n : vertical) {
                    REQUIRE(tuning.pitchAt(n.position) > previous);
                    previous = tuning.pitchAt(n.position);
                    REQUIRE(tuning.pitchClassAt(n.position) == degreePitchClass(key, n.parentDegree));
                    lowest = std::min(lowest, n.position.fret);
                    highest = std::max(highest, n.position.fret);
                }
                REQUIRE(highest - lowest <= (lowest == 0 ? 4 : 3)); // the open position spans one more fret
                REQUIRE(lowest >= 0);
                const auto horizontal = horizontalMajorForm(key, rootOn, tuning);
                REQUIRE(horizontal.size() >= 13);
                previous = -1;
                std::set<int> degrees;
                for (const ScaleNote &n : horizontal) {
                    REQUIRE(n.position.string == static_cast<int>(rootOn));
                    REQUIRE(n.position.fret <= horizontalFretLimit);
                    REQUIRE(tuning.pitchAt(n.position) > previous);
                    previous = tuning.pitchAt(n.position);
                    degrees.insert(n.parentDegree);
                }
                REQUIRE(degrees.size() == 7);
            }
        }
    }
}

TEST_CASE("scale: avoid notes are a semitone above a chord tone, and each mode's characteristic degree")
{
    using namespace cc::theory;
    // Ionian: the 4 is a semitone above the 3 (E->F); nothing else. Lydian's #4 removes it, so Lydian has none.
    CHECK(avoidDegrees(1)[4]);
    CHECK_FALSE(avoidDegrees(1)[2]);
    CHECK_FALSE(avoidDegrees(1)[6]);
    for (int degree = 1; degree <= 7; ++degree) {
        CHECK_FALSE(avoidDegrees(4)[static_cast<std::size_t>(degree)]); // Lydian: no avoid note
    }
    // Mixolydian: the 4 over the dominant 7th (a semitone above the major 3).
    CHECK(avoidDegrees(5)[4]);
    // Characteristic = the defining degree only when it is not an avoid note. Ionian (4), Phrygian (b2) and
    // Aeolian (b6) have none — their defining note is the avoid note; the others keep a clean colour note.
    CHECK(characteristicDegree(1) == 0); // Ionian
    CHECK(characteristicDegree(2) == 6); // Dorian: natural 6
    CHECK(characteristicDegree(3) == 0); // Phrygian: its b2 is an avoid note
    CHECK(characteristicDegree(4) == 4); // Lydian: #4
    CHECK(characteristicDegree(5) == 7); // Mixolydian: b7 (a chord tone)
    CHECK(characteristicDegree(6) == 0); // Aeolian: its b6 is an avoid note
    CHECK(characteristicDegree(7) == 5); // Locrian: b5 (a chord tone)
}
