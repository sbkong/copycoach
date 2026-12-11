// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// Licks (docs/features/lick.md): a file split into its phrases, the key, the move to another key, and the lick
// folder. The file is the hand-written Guitar Pro fixture (tests/fixtures/score/gp-fixture.gp): two bars with
// notes, a bar of rest, one bar of 3/4.
#include "core/project/scorejson.h"
#include "core/routine/lick.h"
#include "core/routine/lickfile.h"
#include "core/score/gpimport.h"
#include "core/theory/keyfinder.h"

#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace cc;
using namespace cc::routine;

namespace
{

std::filesystem::path fixture()
{
    return std::filesystem::path(CC_FIXTURE_DIR) / "score" / "gp-fixture.gp";
}

std::vector<Lick> fixtureLicks()
{
    model::IdGenerator ids = model::IdGenerator::seeded(1);
    const Result<score::ScoreImport> imported = score::importGp(fixture(), ids);
    REQUIRE(imported);
    return splitLicks(*imported, "fallback");
}

std::filesystem::path emptyFolder(const char *name)
{
    const auto folder = std::filesystem::temp_directory_path() / "copycoach-tests" / name;
    std::filesystem::remove_all(folder);
    return folder;
}

/// Every sounding pitch of a score, in order.
std::vector<int> pitchesOf(const model::Score &score)
{
    std::vector<int> pitches;
    for (const model::Measure &measure : score.measures) {
        for (const model::Beat &beat : measure.beats) {
            for (const model::Note &note : beat.notes) {
                pitches.push_back(score.tracks.front().tuning.pitchAt({note.string, note.fret}));
            }
        }
    }
    return pitches;
}

int highestFret(const model::Score &score)
{
    int highest = 0;
    for (const model::Measure &measure : score.measures) {
        for (const model::Beat &beat : measure.beats) {
            for (const model::Note &note : beat.notes) {
                highest = std::max(highest, note.fret);
            }
        }
    }
    return highest;
}

constexpr theory::PitchClass pitchC = 0;
constexpr theory::PitchClass pitchF = 5;
constexpr theory::PitchClass pitchG = 7;
constexpr theory::PitchClass pitchA = 9;

} // namespace

TEST_CASE("lick: a file is split at its bars of rest, each phrase named and keyed")
{
    const std::vector<Lick> licks = fixtureLicks();
    REQUIRE(licks.size() == 2); // bars 1-2, then bar 4 after the bar of rest
    // the free text at a phrase's first bar is its name; without one, the title and its number
    REQUIRE(licks[0].name == "Lick 1");
    REQUIRE(licks[1].name == "CopyCoach fixture 2");
    REQUIRE(licks[0].score.measures.size() == 2);
    REQUIRE(licks[1].score.measures.size() == 1);
    // the phrase starts with what was in force at its first bar
    REQUIRE(licks[0].score.initialTimeSig == model::TimeSignature{4, 4});
    REQUIRE(licks[0].score.initialTempoBpm == 96.0);
    REQUIRE(licks[1].score.initialTimeSig == model::TimeSignature{3, 4});
    REQUIRE(licks[1].score.initialTempoBpm == 60.0);
    REQUIRE_FALSE(licks[1].score.measures.front().timeSig.has_value());
    // a written key signature is taken as it stands; no accidentals in major is estimated from the notes
    REQUIRE(licks[0].key.tonic == pitchG);
    REQUIRE_FALSE(licks[0].key.minor);
    REQUIRE_FALSE(licks[0].key.inferred);
    REQUIRE(licks[1].key.inferred);
    REQUIRE(licks[1].key.tonic == pitchG); // G2 B2 D3
    REQUIRE(licks[0].score.measures[0].chords.front().text == "G7");
}

TEST_CASE("lick: the key estimate reads a major and a minor pitch set")
{
    // C major: the scale, the triad twice as long
    const theory::KeyEstimate major = theory::estimateKey({4, 0, 2, 0, 4, 2, 0, 4, 0, 2, 0, 2});
    REQUIRE(major.tonic == pitchC);
    REQUIRE_FALSE(major.minor);
    // A natural minor with its triad stressed
    const theory::KeyEstimate minor = theory::estimateKey({4, 0, 2, 0, 4, 2, 0, 2, 0, 5, 0, 2});
    REQUIRE(minor.tonic == pitchA);
    REQUIRE(minor.minor);
    REQUIRE(theory::estimateKey({}).correlation == 0.0);
}

TEST_CASE("lick: a move to another key shifts every note along its string and keeps the intervals")
{
    const Lick lick = fixtureLicks().front(); // G major, frets 0..5
    const std::vector<int> original = pitchesOf(lick.score);
    for (theory::PitchClass tonic = 0; tonic < 12; ++tonic) {
        const model::Score moved = transposedLick(lick, tonic);
        const std::vector<int> pitches = pitchesOf(moved);
        REQUIRE(pitches.size() == original.size());
        const int shift = pitches.front() - original.front();
        REQUIRE(theory::wrapPitchClass(shift) == theory::wrapPitchClass(tonic - pitchG));
        for (std::size_t i = 0; i < pitches.size(); ++i) {
            REQUIRE(pitches[i] - original[i] == shift); // one shift for the whole phrase
        }
        REQUIRE(highestFret(moved) <= maxLickFret);
        // the fingering keeps its shape: same strings as written
        for (std::size_t m = 0; m < moved.measures.size(); ++m) {
            for (std::size_t b = 0; b < moved.measures[m].beats.size(); ++b) {
                const auto &now = moved.measures[m].beats[b].notes;
                const auto &then = lick.score.measures[m].beats[b].notes;
                REQUIRE(now.size() == then.size());
                for (std::size_t n = 0; n < now.size(); ++n) {
                    REQUIRE(now[n].string == then[n].string);
                }
            }
        }
    }
    const model::Score inA = transposedLick(lick, pitchA);
    REQUIRE(pitchesOf(inA).front() - original.front() == 2); // up two frets, not down ten
    REQUIRE(inA.measures[0].chords.front().text == "A7");
    REQUIRE(inA.initialKeySig == model::KeySignature{3, false});
    // F is two frets down, but the phrase has open strings: ten frets up is the shift that stays on the board
    REQUIRE(pitchesOf(transposedLick(lick, pitchF)).front() - original.front() == 10);
    REQUIRE(pitchesOf(transposedLick(lick, pitchG)) == original); // its own key: untouched
}

TEST_CASE("lick: a phrase too wide for any shift keeps its pitches and fingers the stragglers elsewhere")
{
    Lick lick = fixtureLicks().front();
    lick.score.measures[0].beats.back().notes[0].fret = 20; // string 1, far up: 0..20 now
    const std::vector<int> original = pitchesOf(lick.score);
    const model::Score moved = transposedLick(lick, theory::transpose(pitchG, 5)); // +5, -7 and +17 all leave the board
    const std::vector<int> pitches = pitchesOf(moved);
    REQUIRE(pitches.size() == original.size());
    for (std::size_t i = 0; i < pitches.size(); ++i) {
        REQUIRE(theory::wrapPitchClass(pitches[i] - original[i]) == 5);
    }
    REQUIRE(highestFret(moved) <= maxLickFret);
}

TEST_CASE("lick: chord names move with the key, bass note included")
{
    REQUIRE(transposedChordName("G7", 2) == "A7");
    REQUIRE(transposedChordName("Bbmaj7/D", 1) == "Bmaj7/Eb");
    REQUIRE(transposedChordName("F#m7b5", 1) == "Gm7b5");
    REQUIRE(transposedChordName("C/E", 7) == "G/B");
    REQUIRE(transposedChordName("N.C.", 3) == "N.C."); // not a note name: left alone
    REQUIRE(transposedChordName("", 3).empty());
}

TEST_CASE("lick folder: a registered file is copied and its licks read again without it")
{
    const auto folder = emptyFolder("licks");
    const auto dropped = emptyFolder("licks-source") / "My Licks.GP";
    std::filesystem::create_directories(dropped.parent_path());
    std::filesystem::copy_file(fixture(), dropped);
    REQUIRE(isLickFile(dropped)); // the extension in any case
    REQUIRE_FALSE(isLickFile("song.mp3"));
    REQUIRE(loadLicks(folder).licks.empty()); // no folder yet: an empty list, not an error

    const Result<std::vector<Lick>> registered = registerLickFile(folder, dropped, "2026-12-11");
    REQUIRE(registered);
    REQUIRE(registered->size() == 2);
    REQUIRE(registered->front().source == "My Licks.GP");
    REQUIRE(registered->front().added == "2026-12-11");
    REQUIRE(std::filesystem::exists(folder / "files" / registered->front().file));
    REQUIRE(registered->front().file == registered->back().file); // one copy for the file's two licks

    std::filesystem::remove(dropped); // the original is not needed again
    LickList list = loadLicks(folder);
    REQUIRE(list.errors.empty());
    REQUIRE(list.licks.size() == 2);
    REQUIRE(list.licks[0].name == "CopyCoach fixture 2"); // same day: by name
    REQUIRE(list.licks[1].name == "Lick 1");
    const Lick &again = list.licks[1];
    REQUIRE(project::scoreToJson(again.score) == project::scoreToJson(registered->front().score));
    REQUIRE(again.key.tonic == registered->front().key.tonic);
    REQUIRE_FALSE(again.key.inferred);

    // what the user edits is kept
    Lick edited = again;
    edited.name = "Blues turnaround";
    edited.genre = "블루스";
    edited.key = LickKey{pitchA, true, false};
    REQUIRE(saveLick(folder, edited));
    list = loadLicks(folder);
    const auto found = std::ranges::find(list.licks, edited.id, &Lick::id);
    REQUIRE(found != list.licks.end());
    REQUIRE(found->name == "Blues turnaround");
    REQUIRE(found->genre == "블루스");
    REQUIRE(found->key.minor);

    // removing one lick keeps the copy the other still came from; removing the last one takes it away
    const std::filesystem::path copy = folder / "files" / edited.file;
    REQUIRE(removeLick(folder, list.licks[0]));
    REQUIRE(std::filesystem::exists(copy));
    REQUIRE(removeLick(folder, list.licks[1]));
    REQUIRE_FALSE(std::filesystem::exists(copy));
    REQUIRE(loadLicks(folder).licks.empty());
}

TEST_CASE("lick folder: files that are not licks are refused, and a damaged lick does not hide the others")
{
    const auto folder = emptyFolder("licks-bad");
    REQUIRE(registerLickFile(folder, "notes.txt", "2026-12-11").error().code == ErrorCode::Unsupported);
    REQUIRE(registerLickFile(folder, "missing.gp", "2026-12-11").error().code == ErrorCode::FileNotFound);
    const auto fixtures = std::filesystem::path(CC_FIXTURE_DIR) / "score";
    REQUIRE(registerLickFile(folder, fixtures / "gp-no-score.gp", "2026-12-11").error().code == ErrorCode::FileCorrupt);
    REQUIRE_FALSE(std::filesystem::exists(folder / "files")); // nothing is copied for a file that was refused

    REQUIRE(registerLickFile(folder, fixture(), "2026-12-11"));
    std::ofstream(folder / "not-a-lick.json") << "{ broken";
    const LickList list = loadLicks(folder);
    REQUIRE(list.licks.size() == 2);
    REQUIRE(list.errors.size() == 1);
}
