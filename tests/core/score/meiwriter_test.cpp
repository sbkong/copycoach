// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// MEI generation (score-data-path.md section 4) checked two ways: a golden MEI text for the import-features
// model (CC_UPDATE_GOLDEN=1 regenerates it) and Verovio itself loading what we write, with our xml:ids found
// again on the page. The spike (f) questions that need no new model fields are answered here too: 7 courses,
// key change scoreDef, tab tuplet + beam, harm, layout time of 100 measures.
#include "core/model/scorebuilder.h"
#include "core/score/meicontext.h"
#include "core/score/meiwriter.h"
#include "core/score/musicxmlimport.h"

#include <catch2/catch_test_macros.hpp>

#include <vrv/toolkit.h>

#include <chrono>
#include <cstdlib>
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

model::Score importedFeatures()
{
    model::IdGenerator ids = model::IdGenerator::seeded(1);
    Result<ScoreImport> r = importMusicXml(fixtures() / "import-features.musicxml", ids);
    REQUIRE(r);
    return std::move(r->score);
}

/// Loads the MEI into Verovio; fails the test when Verovio refuses it.
vrv::Toolkit &loaded(vrv::Toolkit &toolkit, const std::string &mei)
{
    REQUIRE(toolkit.SetResourcePath(CC_VEROVIO_DATA_DIR));
    toolkit.SetOptions(
        R"({"breaks": "auto", "pageWidth": 2100, "adjustPageHeight": true, "footer": "none", "header": "none"})");
    REQUIRE(toolkit.LoadData(mei));
    REQUIRE(toolkit.GetPageCount() >= 1);
    return toolkit;
}

model::Score quarters(std::size_t measures, model::IdGenerator &ids)
{
    model::ScoreSpec spec;
    spec.measures.assign(measures,
                         model::MeasureSpec{{{model::Dur::Quarter, {{1, 3}}},
                                             {model::Dur::Quarter, {{2, 5}}},
                                             {model::Dur::Quarter, {{3, 5}}},
                                             {model::Dur::Quarter, {{4, 5}}}}});
    return model::buildScore(spec, ids);
}

} // namespace

TEST_CASE("mei: the import-features model matches its golden MEI and is deterministic")
{
    const model::Score score = importedFeatures();
    const std::string mei = writeMei(score);
    REQUIRE(mei == writeMei(score));
    const std::filesystem::path path = fixtures() / "import-features.musicxml.golden.mei";
    if (std::getenv("CC_UPDATE_GOLDEN") != nullptr) { // NOLINT(concurrency-mt-unsafe) test only
        std::ofstream(path, std::ios::binary) << mei;
    }
    std::ifstream file(path, std::ios::binary);
    REQUIRE(file);
    std::stringstream expected;
    expected << file.rdbuf();
    REQUIRE(mei == expected.str());
}

TEST_CASE("mei: Verovio loads what we write and finds our ids, sections, chord symbols and ties")
{
    const model::Score score = importedFeatures();
    const std::string mei = writeMei(score);
    vrv::Toolkit toolkit(false);
    loaded(toolkit, mei);
    const model::Beat &first = score.measures[0].beats.front();
    REQUIRE(toolkit.GetPageWithElement("m-" + score.measures[0].id) == 1);
    REQUIRE(toolkit.GetPageWithElement("b-" + first.id) == 1);
    REQUIRE(toolkit.GetPageWithElement("ns-" + first.notes[0].id) == 1);
    REQUIRE(toolkit.GetPageWithElement("n-" + first.notes[0].id) == 1);
    REQUIRE(toolkit.GetPageWithElement("h-" + score.measures[0].chords[0].id) == 1);
    REQUIRE(toolkit.GetPageWithElement("sd-" + score.sections[0].id) == 1);
    REQUIRE(mei.contains("<tie startid=\"#ns-"));
    REQUIRE(mei.contains("<tuplet num=\"3\" numbase=\"2\">"));
    REQUIRE(mei.contains("<harm xml:id=\"h-"));
    REQUIRE(mei.contains("label=\"A\""));
    REQUIRE(mei.contains("label=\"Bridge\""));
    REQUIRE(mei.contains("<meterSig count=\"3\" unit=\"4\" />")); // the change before measure 2
    REQUIRE(mei.contains("<keySig sig=\"1f\" />"));
    REQUIRE(mei.contains("lines=\"6\""));
    REQUIRE(mei.contains("mm=\"100\""));
}

TEST_CASE("mei: tab-only writes one staff per track and Verovio still lays it out")
{
    const model::Score score = importedFeatures();
    const MeiOptions options{true};
    const std::string mei = writeMei(score, options);
    REQUIRE(tabStaffOf(0, options) == 1);
    REQUIRE(tabStaffOf(1, options) == 2);
    REQUIRE_FALSE(mei.contains("shape=\"G\""));
    REQUIRE_FALSE(mei.contains("<grpSym"));
    REQUIRE(mei.contains("<staffDef n=\"2\" notationtype=\"tab.guitar\""));
    vrv::Toolkit toolkit(false);
    loaded(toolkit, mei);
}

// The routine strip (2026-12-03): one <sb/> before bar 1 so Verovio's "encoded" breaks keep every bar on one
// system, and no tempo text (the transport bar shows it).
TEST_CASE("mei: one-system writes a leading system break and tempoMark off drops the tempo text")
{
    model::IdGenerator ids;
    const model::Score score = quarters(12, ids);
    const std::string plain = writeMei(score);
    REQUIRE(plain.contains("<tempo"));
    REQUIRE_FALSE(plain.contains("<sb"));
    const std::string strip = writeMei(score, MeiOptions{.tempoMark = false, .oneSystem = true});
    REQUIRE_FALSE(strip.contains("<tempo"));
    REQUIRE(strip.find("<sb") < strip.find("<measure"));
    REQUIRE(strip.find("<sb", strip.find("<sb") + 1) == std::string::npos);
    vrv::Toolkit toolkit(false);
    REQUIRE(toolkit.SetResourcePath(CC_VEROVIO_DATA_DIR));
    toolkit.SetOptions(R"({"breaks": "encoded", "pageWidth": 1000, "adjustPageHeight": true})");
    REQUIRE(toolkit.LoadData(strip));
    REQUIRE(toolkit.GetPageCount() == 1); // twelve bars on a narrow page would wrap under breaks auto
    const std::string svg = toolkit.RenderToSVG(1);
    const std::size_t firstSystem = svg.find("class=\"system\"");
    REQUIRE(firstSystem != std::string::npos);
    REQUIRE(svg.find("class=\"system\"", firstSystem + 1) == std::string::npos);
}

// Plain TAB like Guitar Pro (user 2026-12-03): 75 % staff, no tabDurSym on notes and no beams; a rest keeps its
// symbol.
TEST_CASE("mei: tab without rhythm writes a smaller staff, no duration symbols on notes and no beams")
{
    const model::Score score = importedFeatures();
    const MeiOptions plain{.tabOnly = true, .tabScalePercent = 75, .tabRhythm = false};
    const std::string mei = writeMei(score, plain);
    REQUIRE(mei.contains("notationtype=\"tab.guitar\" scale=\"75%\""));
    REQUIRE(mei.contains("<rend fontsize=\"76%\">")); // chord symbols back at the notation size: 100 / (0.75 * 1.75)
    REQUIRE_FALSE(mei.contains("<beam"));
    REQUIRE_FALSE(writeMei(score, MeiOptions{.tabOnly = true}).contains("<rend fontsize"));
    const std::string withRhythm = writeMei(score, MeiOptions{.tabOnly = true});
    REQUIRE(withRhythm.contains("<beam"));
    std::size_t symbols = 0;
    for (std::size_t at = mei.find("<tabDurSym"); at != std::string::npos; at = mei.find("<tabDurSym", at + 1)) {
        ++symbols;
    }
    std::size_t rests = 0;
    for (const model::Measure &measure : score.measures) {
        for (const model::Beat &beat : measure.beats) {
            rests += beat.rest ? 1 : 0;
        }
    }
    REQUIRE(symbols == rests);
    vrv::Toolkit toolkit(false);
    loaded(toolkit, mei);
}

TEST_CASE("mei: a beat's pick stroke is written as a down-bow or up-bow sign and Verovio draws it")
{
    // rudiment.md section 5: B2 on string 5 down, E2 on string 4 up, as eighths.
    model::ScoreSpec spec;
    model::MeasureSpec measure;
    for (int i = 0; i < 8; ++i) {
        model::BeatSpec beat{model::Dur::Eighth, {theory::StringFret{i % 2 == 0 ? 5 : 4, 2}}, false};
        beat.pick = i % 2 == 0 ? theory::PickStroke::Down : theory::PickStroke::Up;
        measure.beats.push_back(beat);
    }
    spec.measures.push_back(measure);
    model::IdGenerator ids = model::IdGenerator::seeded(1);
    const model::Score score = model::buildScore(spec, ids);
    const auto count = [](const std::string &text, const std::string &what) {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1)) {
            ++n;
        }
        return n;
    };
    MeiOptions notation;
    notation.notationOnly = true;
    const std::string mei = writeMei(score, notation);
    REQUIRE(count(mei, "artic=\"dnbow\"") == 4);
    REQUIRE(count(mei, "artic=\"upbow\"") == 4);
    vrv::Toolkit toolkit(false);
    const std::string svg = loaded(toolkit, mei).RenderToSVG(1);
    REQUIRE(count(mei, "<beam>") == 4); // two eighths to the beat, beamed (plain beats too since 2026-12-10)
    REQUIRE(count(svg, "#E610") == 4); // SMuFL stringsDownBow
    REQUIRE(count(svg, "#E612") == 4); // SMuFL stringsUpBow
    // The TAB staff carries none: Verovio 6.3.0 ignores <artic> in a tabGrp and crashes on one in a tab note.
    MeiOptions tab;
    tab.tabOnly = true;
    tab.tabRhythm = false;
    REQUIRE_FALSE(writeMei(score, tab).contains("<artic"));
}

TEST_CASE("mei: spelling follows the key signature and marks the key's own accidentals as gestural")
{
    using detail::spell;
    const model::KeySignature c{0, false};
    const model::KeySignature g{1, false};
    const model::KeySignature f{-1, false};
    REQUIRE(spell(64, c).pname == 'e');
    REQUIRE(spell(64, c).accid.empty());
    REQUIRE(spell(64, c).octave == 4);
    REQUIRE(spell(61, c).pname == 'd'); // C sharp spelled as D flat in C
    REQUIRE(spell(61, c).accid == "f");
    REQUIRE_FALSE(spell(61, c).inKey);
    REQUIRE(spell(66, g).pname == 'f');
    REQUIRE(spell(66, g).accid == "s");
    REQUIRE(spell(66, g).inKey);
    REQUIRE(spell(65, g).accid == "n"); // F natural against the key's F sharp
    REQUIRE(spell(70, f).pname == 'b');
    REQUIRE(spell(70, f).inKey);
    REQUIRE(spell(71, f).accid == "n");
}

TEST_CASE("mei: spike (f) items that need no new model fields, answered by loading into Verovio")
{
    model::IdGenerator ids = model::IdGenerator::seeded(3);
    SECTION("seven courses")
    {
        model::Score score = quarters(1, ids);
        score.tracks[0].tuning.strings.push_back(35); // low B
        const std::string mei = writeMei(score);
        REQUIRE(mei.contains("lines=\"7\""));
        REQUIRE(mei.contains("<course n=\"7\""));
        vrv::Toolkit toolkit(false);
        loaded(toolkit, mei);
    }
    SECTION("key change in the middle, tab tuplet with beams")
    {
        model::Score score = quarters(3, ids);
        score.measures[1].keySig = model::KeySignature{3, false};
        for (model::Beat &beat : score.measures[2].beats) {
            beat.dur = model::Dur::Eighth;
            beat.tuplet = model::Tuplet{3, 2};
        }
        score.measures[2].beats[1].tick = 320;
        score.measures[2].beats[2].tick = 640;
        score.measures[2].beats[3].tick = 960;
        const std::string mei = writeMei(score);
        REQUIRE(mei.contains("<keySig sig=\"3s\" />"));
        REQUIRE(mei.contains(
            "<tuplet num=\"3\" numbase=\"2\">\n                    <beam>\n                      <tabGrp"));
        vrv::Toolkit toolkit(false);
        loaded(toolkit, mei);
        REQUIRE(toolkit.GetPageWithElement("b-" + score.measures[2].beats[1].id) == 1);
    }
    SECTION("one hundred measures lay out in bounded time")
    {
        const model::Score score = quarters(100, ids);
        const std::string mei = writeMei(score);
        vrv::Toolkit toolkit(false);
        const auto start = std::chrono::steady_clock::now();
        loaded(toolkit, mei);
        const auto elapsed =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
        INFO("100 measures: " << elapsed.count() << " ms, pages " << toolkit.GetPageCount());
        REQUIRE(elapsed < std::chrono::seconds(20)); // debug build; the number itself goes to the doc
        REQUIRE(toolkit.GetPageWithElement("m-" + score.measures[99].id) >= 1);
    }
}

namespace
{

std::size_t countOf(const std::string &text, const std::string &what)
{
    std::size_t n = 0;
    for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1)) {
        ++n;
    }
    return n;
}

/// Bar 1: three eighth triplets, then a quarter and an eighth under one. Bar 2: string 1 fret 15 tied into the
/// next beat, then a chord whose string 1 is tied on while string 2 moves a fret.
model::Score tupletsAndTies()
{
    model::ScoreSpec spec;
    spec.timeSig = {6, 4}; // room for the eleven written values; the ratio brings them back to four beats
    model::MeasureSpec triplets;
    for (int i = 0; i < 11; ++i) {
        triplets.beats.push_back({i == 9 ? model::Dur::Quarter : model::Dur::Eighth, {{2, 5 + (i % 3)}}});
    }
    const model::MeasureSpec ties{{{model::Dur::Quarter, {{1, 15}}, true},
                                   {model::Dur::Quarter, {{1, 15}}},
                                   {model::Dur::Quarter, {{1, 15}, {2, 13}}, true},
                                   {model::Dur::Quarter, {{1, 15}, {2, 12}}}}};
    spec.measures = {triplets, ties};
    model::IdGenerator ids = model::IdGenerator::seeded(1);
    model::Score score = model::buildScore(spec, ids);
    score.initialTimeSig = {4, 4};
    model::Tick tick = 0;
    for (model::Beat &beat : score.measures[0].beats) {
        beat.tuplet = model::Tuplet{3, 2};
        beat.tick = tick;
        tick += beat.ticks();
    }
    REQUIRE(tick == 4 * theory::ticksPerQuarter);
    return score;
}

} // namespace

TEST_CASE("mei: tuplets in a row are one group each, on the staff and in the TAB")
{
    // User 2026-12-12: three triplets drew one long bracket. A group is num of its shortest value.
    const model::Score score = tupletsAndTies();
    const std::string notation = writeMei(score, MeiOptions{.notationOnly = true});
    REQUIRE(countOf(notation, "<tuplet ") == 4); // 3 + 3 + 3 eighths, then quarter + eighth
    REQUIRE(countOf(writeMei(score, MeiOptions{.tabOnly = true}), "<tuplet ") == 4);
    vrv::Toolkit toolkit(false);
    const std::string svg = loaded(toolkit, notation).RenderToSVG(1);
    REQUIRE(countOf(svg, "class=\"tupletNum\"") == 4); // four "3"s drawn
    // a run the bar cuts short stays one group
    model::Score cut = score;
    cut.measures[0].beats.resize(2);
    REQUIRE(countOf(writeMei(cut, MeiOptions{.notationOnly = true}), "<tuplet ") == 1);
}

TEST_CASE("mei: compound time beams its eighths in threes, simple time by the beat")
{
    // 2026-12-16: every eighth of a 6/8 bar stood alone with its own flag (the beam followed the eighth-note beat).
    const auto eighthsIn = [](model::TimeSignature meter, int count) {
        model::ScoreSpec spec;
        spec.timeSig = meter;
        model::MeasureSpec bar;
        for (int i = 0; i < count; ++i) {
            bar.beats.push_back({model::Dur::Eighth, {{2, 5}}});
        }
        spec.measures = {bar};
        model::IdGenerator ids = model::IdGenerator::seeded(1);
        return writeMei(model::buildScore(spec, ids), MeiOptions{.notationOnly = true});
    };
    REQUIRE(countOf(eighthsIn({6, 8}, 6), "<beam>") == 2);
    REQUIRE(countOf(eighthsIn({12, 8}, 12), "<beam>") == 4);
    REQUIRE(countOf(eighthsIn({3, 8}, 3), "<beam>") == 1);
    REQUIRE(countOf(eighthsIn({3, 4}, 6), "<beam>") == 3);
    REQUIRE(countOf(eighthsIn({5, 8}, 5), "<beam>") == 0); // not a meter of threes: the eighth stays the beat
}

TEST_CASE("mei: a break before each section puts every section on a system of its own")
{
    // A page of rhythm patterns (user 2026-12-16): each pattern a line under its number.
    model::ScoreSpec spec;
    const model::MeasureSpec bar{{{model::Dur::Whole, {{2, 5}}}}};
    spec.measures = {bar, bar, bar, bar, bar, bar};
    model::IdGenerator ids = model::IdGenerator::seeded(1);
    model::Score score = model::buildScore(spec, ids);
    score.sections = {model::Section{"p-1", 0, "1", {}},
                      model::Section{"p-2", 2, "2", {}},
                      model::Section{"p-3", 4, "3", {}}};
    REQUIRE(countOf(writeMei(score, MeiOptions{.notationOnly = true}), "<sb") == 0);
    REQUIRE(countOf(writeMei(score, MeiOptions{.notationOnly = true, .oneSystem = true}), "<sb") == 1);
    const std::string mei =
        writeMei(score, MeiOptions{.notationOnly = true, .oneSystem = true, .breakAtSections = true});
    REQUIRE(countOf(mei, "<sb") == 3);
    REQUIRE(mei.contains("mnum.visible=\"false\"")); // the section's label is the number that counts
    // without letters only a section's name is written: the rhythm page shows "Swing feel", never a number
    score.sections[1].name = "Swing feel";
    const std::string plain = writeMei(score, MeiOptions{.notationOnly = true, .sectionLetters = false});
    REQUIRE(countOf(plain, "<dir ") == 1);
    REQUIRE(plain.contains("Swing feel"));
    REQUIRE_FALSE(plain.contains("fontweight=\"bold\""));
    vrv::Toolkit toolkit(false);
    REQUIRE(toolkit.SetResourcePath(CC_VEROVIO_DATA_DIR));
    toolkit.SetOptions(R"({"breaks": "encoded", "pageWidth": 2100, "adjustPageHeight": true})"); // as the strip
    REQUIRE(toolkit.LoadData(mei));
    REQUIRE(toolkit.GetPageCount() == 1);
    REQUIRE(countOf(toolkit.RenderToSVG(1), "class=\"system\"") == 3);
}

TEST_CASE("mei: clef and key signature stand on the first system only when asked")
{
    // User 2026-12-17: a line need not start with the clef and the key again unless one of them changes. Upstream
    // Verovio redraws both on every system; our build reads a type on the scoreDef (third_party/verovio-patches).
    model::ScoreSpec spec;
    const model::MeasureSpec bar{{{model::Dur::Whole, {{2, 5}}}}};
    spec.measures = {bar, bar, bar, bar, bar, bar};
    model::IdGenerator ids = model::IdGenerator::seeded(1);
    model::Score score = model::buildScore(spec, ids);
    score.initialKeySig = model::KeySignature{2, false};
    score.sections = {model::Section{"p-1", 0, "1", {}},
                      model::Section{"p-2", 2, "2", {}},
                      model::Section{"p-3", 4, "3", {}}};
    const auto drawn = [](const model::Score &what, bool firstOnly, const char *cls) {
        const MeiOptions options{.notationOnly = true,
                                 .oneSystem = true,
                                 .breakAtSections = true,
                                 .signaturesOnFirstSystemOnly = firstOnly};
        vrv::Toolkit toolkit(false);
        REQUIRE(toolkit.SetResourcePath(CC_VEROVIO_DATA_DIR));
        toolkit.SetOptions(R"({"breaks": "encoded", "pageWidth": 2100, "adjustPageHeight": true})");
        REQUIRE(toolkit.LoadData(writeMei(what, options)));
        const std::string svg = toolkit.RenderToSVG(1);
        REQUIRE(countOf(svg, "class=\"system\"") == 3);
        return countOf(svg, std::string("class=\"") + cls + "\"");
    };
    REQUIRE(drawn(score, false, "clef") == 3); // as upstream: every system
    REQUIRE(drawn(score, false, "keySig") == 3);
    REQUIRE(drawn(score, true, "clef") == 1); // the first system only
    REQUIRE(drawn(score, true, "keySig") == 1);
    score.measures[4].keySig = model::KeySignature{-1, false}; // the key changes where the third system starts
    REQUIRE(drawn(score, true, "keySig") >= 2); // shown again where it changes
    REQUIRE(drawn(score, true, "clef") == 1);
}

TEST_CASE("mei: a note tied from the beat before is drawn once in the TAB and keeps its tie on the staff")
{
    // User 2026-12-12: a tied 15 read "15 15" in the TAB, as if picked twice.
    const model::Score score = tupletsAndTies();
    const std::string notation = writeMei(score, MeiOptions{.notationOnly = true});
    REQUIRE(countOf(notation, "<tie ") == 3); // string 1 twice, and the chord's string 2 as the model says
    REQUIRE(countOf(notation, "pname=\"g\" oct=\"5\"") == 4); // the staff still shows all four
    for (const bool rhythm : {false, true}) {
        MeiOptions tab;
        tab.tabOnly = true;
        tab.tabRhythm = rhythm;
        const std::string mei = writeMei(score, tab);
        REQUIRE(countOf(mei, "tab.fret=\"15\"") == 2); // where it is picked: beats 1 and 3
        REQUIRE(countOf(mei, "tab.fret=\"13\"") == 1);
        REQUIRE(countOf(mei, "tab.fret=\"12\"") == 1); // another fret is another note, tie flag or not
        REQUIRE(countOf(mei, "<tabGrp ") == 15); // every beat keeps its place in time
        vrv::Toolkit toolkit(false);
        REQUIRE_FALSE(loaded(toolkit, mei).RenderToSVG(1).empty()); // a tabGrp without notes lays out
    }
    // both staves together, as the copy view and 오선보+TAB show them
    vrv::Toolkit toolkit(false);
    REQUIRE_FALSE(loaded(toolkit, writeMei(score, MeiOptions{})).RenderToSVG(1).empty());
}
