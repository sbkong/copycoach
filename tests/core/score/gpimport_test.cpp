// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// Guitar Pro 7 / 8 import (docs/features/lick.md section 14). The fixture is written by hand in the shape of a
// Guitar Pro 8 score.gpif (tests/fixtures/score/gp-fixture.gpif) and packed as gp-fixture.gp; no file of anyone
// else's is in the repository.
#include "core/project/scorejson.h"
#include "core/score/gpimport.h"

#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace cc;
using namespace cc::score;

namespace
{

std::filesystem::path fixtures()
{
    return std::filesystem::path(CC_FIXTURE_DIR) / "score";
}

std::string gpifText()
{
    std::ifstream file(fixtures() / "gp-fixture.gpif", std::ios::binary);
    REQUIRE(file);
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

ScoreImport importGpif(const std::string &xml)
{
    model::IdGenerator ids = model::IdGenerator::seeded(1);
    Result<ScoreImport> r = importGpifData(xml, "fixture.gpif", ids);
    INFO((r ? std::string{} : r.error().detail));
    REQUIRE(r);
    return std::move(*r);
}

const model::Beat &beatAt(const model::Score &score, std::size_t measure, model::Tick tick)
{
    for (const model::Beat &beat : score.measures[measure].beats) {
        if (beat.tick == tick) {
            return beat;
        }
    }
    FAIL("no beat at measure " << measure << " tick " << tick);
}

bool warned(const ScoreImport &in, const std::string &part)
{
    return std::ranges::any_of(in.warnings, [&part](const std::string &warning) {
        return warning.contains(part);
    });
}

/// Replaces the first occurrence, so one fixture gives the variants.
std::string with(std::string text, const std::string &from, const std::string &to)
{
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    return text.replace(at, from.size(), to);
}

constexpr model::Tick quarter = 960;

} // namespace

TEST_CASE("gp: header, track, tuning, meter, key, tempo, swing and section of the fixture")
{
    const ScoreImport in = importGpif(gpifText());
    const model::Score &score = in.score;
    REQUIRE(in.title == "CopyCoach fixture");
    REQUIRE(in.credits == std::vector<std::string>{"test lick"});
    REQUIRE(score.tracks.size() == 1);
    REQUIRE(score.tracks[0].name == "Guitar");
    // the file lists the strings low to high; the model's string 1 is the highest
    REQUIRE(score.tracks[0].tuning.strings == std::vector<theory::Midi>{64, 59, 55, 50, 45, 40});
    REQUIRE(score.tracks[0].tuning.capo == 0);
    REQUIRE(score.measures.size() == 4);
    REQUIRE(score.initialTimeSig == model::TimeSignature{4, 4});
    REQUIRE(score.initialKeySig == model::KeySignature{1, false});
    REQUIRE(score.initialTempoBpm == 96.0);
    REQUIRE(score.initialSwingRatio == 2.0 / 3.0); // Triplet8th
    REQUIRE(score.sections.size() == 1);
    REQUIRE(score.sections[0].startMeasure == 0);
    REQUIRE(score.sections[0].letter == "A");
    REQUIRE(score.sections[0].name == "Lick");
    // changes sit on the measure they start at
    REQUIRE(score.measures[2].keySig == model::KeySignature{0, false});
    REQUIRE(score.measures[2].tempoBpm == 60.0);
    REQUIRE(score.measures[3].timeSig == model::TimeSignature{3, 4});
    REQUIRE(score.measures[3].swingRatio == model::straightSwing);
    REQUIRE_FALSE(score.measures[1].keySig.has_value());
    REQUIRE_FALSE(score.measures[1].tempoBpm.has_value());
}

TEST_CASE("gp: beats carry string and fret as written, dots, tuplets, ties and rests")
{
    const ScoreImport in = importGpif(gpifText());
    const model::Score &score = in.score;
    // bar 1: quarter rest | eighth | eighth | three triplet eighths | quarter tied on
    REQUIRE(score.measures[0].beats.size() == 7);
    REQUIRE(beatAt(score, 0, 0).rest);
    REQUIRE(beatAt(score, 0, 0).dur == model::Dur::Quarter);
    const model::Beat &open = beatAt(score, 0, quarter);
    REQUIRE(open.dur == model::Dur::Eighth);
    REQUIRE(open.notes.size() == 1);
    REQUIRE(open.notes[0].string == 3); // GPIF string 3 from the bottom = the G string = the model's string 3
    REQUIRE(open.notes[0].fret == 0);
    REQUIRE(beatAt(score, 0, quarter + 480).notes[0].string == 2); // GPIF string 4 = the B string
    REQUIRE(beatAt(score, 0, quarter + 480).notes[0].fret == 3);
    for (const model::Tick tick : {2 * quarter, (2 * quarter) + 320, (2 * quarter) + 640}) {
        const model::Beat &triplet = beatAt(score, 0, tick);
        REQUIRE(triplet.dur == model::Dur::Eighth);
        REQUIRE(triplet.tuplet.has_value());
        REQUIRE(triplet.tuplet->num == 3);
        REQUIRE(triplet.tuplet->numbase == 2);
    }
    REQUIRE(beatAt(score, 0, (2 * quarter) + 640).notes[0].string == 1);
    const model::Beat &tied = beatAt(score, 0, 3 * quarter);
    REQUIRE(tied.notes[0].tieToNext); // <Tie origin="true">
    REQUIRE(tied.notes[0].fret == 5);
    // bar 2: the grace beat is left out, so the dotted half starts the bar
    REQUIRE(score.measures[1].beats.size() == 2);
    const model::Beat &held = beatAt(score, 1, 0);
    REQUIRE(held.dur == model::Dur::Half);
    REQUIRE(held.dots == 1);
    REQUIRE_FALSE(held.notes[0].tieToNext); // the tie's destination, not an origin
    const model::Beat &pair = beatAt(score, 1, 3 * quarter);
    REQUIRE(pair.notes.size() == 2);
    REQUIRE(pair.notes[0].string == 3);
    REQUIRE(pair.notes[1].string == 2);
    // bar 3: a whole rest; bar 4: three quarters on the low strings, in 3/4
    REQUIRE(score.measures[2].beats.size() == 1);
    REQUIRE(score.measures[2].beats[0].rest);
    REQUIRE(score.measures[2].beats[0].dur == model::Dur::Whole);
    REQUIRE(score.measures[3].beats.size() == 3);
    REQUIRE(beatAt(score, 3, 0).notes[0].string == 6);
    REQUIRE(beatAt(score, 3, 0).notes[0].fret == 3);
    REQUIRE(beatAt(score, 3, 2 * quarter).notes[0].string == 4);
    REQUIRE(score.totalTicks() == (3 * 4 * quarter) + (3 * quarter));
}

TEST_CASE("gp: chord names and free text land on their beat, and what the model cannot hold is reported")
{
    const ScoreImport in = importGpif(gpifText());
    REQUIRE(in.score.measures[0].chords.size() == 1);
    REQUIRE(in.score.measures[0].chords[0].text == "G7");
    REQUIRE(in.score.measures[0].chords[0].tick == quarter);
    REQUIRE(in.texts.size() == 1);
    REQUIRE(in.texts[0].measure == 0);
    REQUIRE(in.texts[0].tick == quarter);
    REQUIRE(in.texts[0].text == "Lick 1");
    REQUIRE(in.warnings.size() == 2);
    REQUIRE(warned(in, "1 grace notes are not read"));
    REQUIRE(warned(in, "1 muted notes are read as normal notes"));
}

TEST_CASE("gp: the packed file gives the same score as the XML inside it")
{
    model::IdGenerator ids = model::IdGenerator::seeded(1);
    const Result<ScoreImport> packed = importGp(fixtures() / "gp-fixture.gp", ids);
    INFO((packed ? std::string{} : packed.error().detail));
    REQUIRE(packed);
    const ScoreImport plain = importGpif(gpifText());
    REQUIRE(project::scoreToJson(packed->score) == project::scoreToJson(plain.score));
    REQUIRE(packed->title == plain.title);
    REQUIRE(packed->warnings == plain.warnings);
}

TEST_CASE("gp: a capo, an odd tuning, extra voices, repeats and an unknown feel are handled and said")
{
    const std::string base = gpifText();
    const ScoreImport capo = importGpif(with(base, "<Fret>0</Fret></Property>", "<Fret>2</Fret></Property>"));
    REQUIRE(capo.score.tracks[0].tuning.capo == 2);
    // three strings: not a tuning the model holds -> standard tuning, with a warning
    const ScoreImport odd =
        importGpif(with(base, "<Pitches>40 45 50 55 59 64</Pitches>", "<Pitches>40 45 50</Pitches>"));
    REQUIRE(odd.score.tracks[0].tuning.strings.size() == 6);
    REQUIRE(warned(odd, "standard tuning assumed"));
    // a third voice in bar 1 (pointing at bar 4's beats): not read, said once
    const ScoreImport voices = importGpif(with(base, "<Voices>0 -1 -1 -1</Voices>", "<Voices>0 -1 3 -1</Voices>"));
    REQUIRE(voices.score.measures[0].beats.size() == 7);
    REQUIRE(warned(voices, "voices 3 and 4 are not read"));
    const ScoreImport repeat =
        importGpif(with(base, "<DoubleBar />", "<Repeat start=\"true\" end=\"false\" count=\"0\" />"));
    REQUIRE(repeat.score.measures.size() == 4);
    REQUIRE(warned(repeat, "repeats, endings and jumps are not read"));
    const ScoreImport feel =
        importGpif(with(base, "<TripletFeel>Triplet8th</TripletFeel>", "<TripletFeel>Scottish8th</TripletFeel>"));
    REQUIRE(feel.score.initialSwingRatio == model::straightSwing);
    REQUIRE(warned(feel, "played straight"));
    // a note whose string the tuning does not have falls back to the lowest fret that sounds its MIDI number
    const ScoreImport fallback = importGpif(with(base, "<String>3</String>", "<String>9</String>"));
    const model::Beat &moved = beatAt(fallback.score, 0, quarter);
    REQUIRE(moved.notes[0].string == 3); // MIDI 55 = the open G string
    REQUIRE(moved.notes[0].fret == 0);
}

TEST_CASE("gp: missing, damaged, empty and older files are refused with the right code")
{
    model::IdGenerator ids;
    REQUIRE(importGp(fixtures() / "no-such-file.gp", ids).error().code == ErrorCode::FileNotFound);
    // a zip without Content/score.gpif
    REQUIRE(importGp(fixtures() / "gp-no-score.gp", ids).error().code == ErrorCode::FileCorrupt);
    // not a zip at all: the hand-written XML under a .gp name is "not a Guitar Pro 7 or 8 file"
    REQUIRE(importGp(fixtures() / "gp-fixture.gpif", ids).error().code == ErrorCode::FileCorrupt);
    const auto temp = std::filesystem::temp_directory_path() / "copycoach-tests" / "gpimport";
    std::filesystem::create_directories(temp);
    const auto write = [&temp](const char *name, const std::string &bytes) {
        std::ofstream(temp / name, std::ios::binary) << bytes;
        return temp / name;
    };
    // the older formats are named in the error, not mistaken for damage
    const Result<ScoreImport> gp5 = importGp(write("old.gp5", std::string("\x18") + "FICHIER GUITAR PRO v5.10"), ids);
    REQUIRE(gp5.error().code == ErrorCode::Unsupported);
    REQUIRE(importGp(write("old.gpx", "BCFZ and then some bytes"), ids).error().code == ErrorCode::Unsupported);
    REQUIRE(importGp(write("empty.gp", ""), ids).error().code == ErrorCode::FileCorrupt);
    // the XML side: junk, another root, no tracks, no bars
    REQUIRE(importGpifData("<GPIF", "x", ids).error().code == ErrorCode::FileCorrupt);
    REQUIRE(importGpifData("<score-partwise/>", "x", ids).error().code == ErrorCode::FileCorrupt);
    REQUIRE(importGpifData("<GPIF><Tracks/></GPIF>", "x", ids).error().code == ErrorCode::FileCorrupt);
    const std::string noBars = "<GPIF><Tracks><Track id=\"0\"><Name>G</Name></Track></Tracks><MasterBars/></GPIF>";
    REQUIRE(importGpifData(noBars, "x", ids).error().code == ErrorCode::FileCorrupt);
}
