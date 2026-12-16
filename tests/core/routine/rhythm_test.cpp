// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// Module 07 "rhythm" (docs/features/rhythm.md): a registered page cut into its numbered patterns, and a pattern
// given notes on one note, a scale or a chord in the key being practised. The patterns here are written for the
// test; no book's exercise is in the repository.
#include "core/model/scorebuilder.h"
#include "core/project/scorejson.h"
#include "core/routine/lick.h"
#include "core/routine/lickfile.h"
#include "core/routine/rhythm.h"
#include "core/routine/sequencer.h"
#include "core/score/gpimport.h"
#include "core/score/meiwriter.h"
#include "core/theory/chord.h"

#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace cc;
using namespace cc::routine;

namespace
{

const theory::Tuning &standardTuning()
{
    static const theory::Tuning tuning = theory::Tuning::standardSix();
    return tuning;
}

/// Eight bars on one note: quarter, two eighths, a half tied into the next bar's quarter, and a bar of rest last.
score::ScoreImport page()
{
    using model::Dur;
    const theory::StringFret a{3, 2};
    const model::MeasureSpec first{
        {{Dur::Quarter, {a}}, {Dur::Eighth, {a}}, {Dur::Eighth, {a}}, {Dur::Half, {a}, true}}};
    const model::MeasureSpec second{{{Dur::Quarter, {a}}, {Dur::Quarter, {}}, {Dur::Half, {a}}}};
    const model::MeasureSpec silent{{{Dur::Whole, {}}}};
    model::ScoreSpec spec;
    spec.measures = {first, second, first, second, first, second, second, silent};
    model::IdGenerator ids = model::IdGenerator::seeded(1);
    score::ScoreImport imported;
    imported.score = model::buildScore(spec, ids);
    imported.title = " Eighth notes ";
    return imported;
}

std::vector<theory::StringFret> positionsOf(const model::Score &score)
{
    std::vector<theory::StringFret> positions;
    for (const model::Measure &measure : score.measures) {
        for (const model::Beat &beat : measure.beats) {
            for (const model::Note &note : beat.notes) {
                positions.push_back({note.string, note.fret});
            }
        }
    }
    return positions;
}

bool inMajor(theory::PitchClass major, theory::PitchClass pitchClass)
{
    for (int degree = 1; degree <= theory::degreesPerScale; ++degree) {
        if (theory::degreePitchClass(major, degree) == pitchClass) {
            return true;
        }
    }
    return false;
}

std::size_t countOf(const std::string &text, const std::string &what)
{
    std::size_t n = 0;
    for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1)) {
        ++n;
    }
    return n;
}

} // namespace

TEST_CASE("rhythm: a page is cut at the bars that carry a number, else every four bars")
{
    score::ScoreImport marked = page();
    marked.texts = {{0, 0, "31"}, {4, 0, " 32 "}, {5, 480, "a remark inside a bar"}};
    const std::vector<Lick> patterns = splitPatterns(marked, "file name");
    REQUIRE(patterns.size() == 2);
    REQUIRE(patterns[0].name == "31");
    REQUIRE(patterns[1].name == "32");
    REQUIRE(patterns[0].genre == "Eighth notes"); // the page's topic
    REQUIRE(patterns[0].score.measures.size() == 4);
    REQUIRE(patterns[1].score.measures.size() == 4); // the bar of rest at its end belongs to it
    REQUIRE_FALSE(patterns[0].key.inferred); // a pattern has no key to estimate

    // no numbers in the file: four bars a pattern, counted from one
    const std::vector<Lick> counted = splitPatterns(page(), "file name");
    REQUIRE(counted.size() == 2);
    REQUIRE(counted[0].name == "1");
    REQUIRE(counted[1].name == "2");

    // a file without a title takes the fallback; a stretch of nothing but rests is no pattern
    score::ScoreImport untitled = page();
    untitled.title.clear();
    untitled.score.measures.resize(4);
    untitled.score.measures.push_back(untitled.score.measures.front());
    for (model::Beat &beat : untitled.score.measures.back().beats) {
        beat.rest = true;
        beat.notes.clear();
    }
    const std::vector<Lick> one = splitPatterns(untitled, "file name");
    REQUIRE(one.size() == 1);
    REQUIRE(one[0].genre == "file name");
}

TEST_CASE("rhythm: the line starts on the tonic and climbs; a chord takes 1 3 5 7")
{
    for (theory::PitchClass major = 0; major < 12; ++major) {
        const auto one = rhythmLine(major, RhythmVoice::OneNote, standardTuning());
        REQUIRE(one.size() == 1);
        REQUIRE(standardTuning().pitchClassAt(one.front()) == major);
        const auto scale = rhythmLine(major, RhythmVoice::Scale, standardTuning());
        REQUIRE(scale.size() >= 8); // an octave and more in one position
        REQUIRE(scale.front() == one.front());
        for (std::size_t i = 0; i < scale.size(); ++i) {
            REQUIRE(inMajor(major, standardTuning().pitchClassAt(scale[i])));
            REQUIRE((i == 0 || standardTuning().pitchAt(scale[i]) > standardTuning().pitchAt(scale[i - 1])));
        }
        const auto chord = rhythmLine(major, RhythmVoice::ChordTone, standardTuning());
        REQUIRE(chord.size() >= 4);
        for (const theory::StringFret &position : chord) {
            const int above = theory::wrapPitchClass(standardTuning().pitchClassAt(position) - major);
            REQUIRE((above == 0 || above == 4 || above == 7 || above == 11)); // Imaj7
        }
    }
}

TEST_CASE("rhythm: a pattern keeps its lengths, rests and ties and takes its notes from the voice")
{
    const Lick pattern = splitPatterns(page(), "x").front();
    constexpr theory::PitchClass g = 7;
    const model::Score one =
        voicedPattern(pattern.score, g, RhythmVoice::OneNote, RhythmFeel::Straight, standardTuning());
    REQUIRE(one.measures.size() == 4);
    REQUIRE(one.initialKeySig == model::KeySignature{1, false});
    REQUIRE(one.initialSwingRatio == model::straightSwing);
    const std::vector<theory::StringFret> same = positionsOf(one);
    REQUIRE(std::ranges::all_of(same, [&same](theory::StringFret position) {
        return position == same.front();
    }));
    REQUIRE(standardTuning().pitchClassAt(same.front()) == g);
    for (std::size_t m = 0; m < one.measures.size(); ++m) { // the rhythm itself is untouched
        REQUIRE(one.measures[m].beats.size() == pattern.score.measures[m].beats.size());
        for (std::size_t b = 0; b < one.measures[m].beats.size(); ++b) {
            const model::Beat &now = one.measures[m].beats[b];
            const model::Beat &then = pattern.score.measures[m].beats[b];
            REQUIRE(now.dur == then.dur);
            REQUIRE(now.rest == then.rest);
            REQUIRE(now.tick == then.tick);
            REQUIRE((now.rest || now.notes.front().tieToNext == then.notes.front().tieToNext));
        }
    }

    // up the scale a step a note; the tied quarter of bar 2 holds the half note's place
    const model::Score scale = voicedPattern(pattern.score, g, RhythmVoice::Scale, RhythmFeel::Swing, standardTuning());
    REQUIRE(scale.initialSwingRatio == tripletSwing); // swing: long-short, the notation as written
    // "written" leaves the pattern's own swing alone, bar by bar; the other two overrule it
    model::Score marked = pattern.score;
    marked.initialSwingRatio = tripletSwing;
    marked.measures[2].swingRatio = model::straightSwing;
    const model::Score kept = voicedPattern(marked, g, RhythmVoice::OneNote, RhythmFeel::Written, standardTuning());
    REQUIRE(kept.swingAt(1) == tripletSwing);
    REQUIRE(kept.swingAt(3) == model::straightSwing);
    const model::Score swung = voicedPattern(marked, g, RhythmVoice::OneNote, RhythmFeel::Swing, standardTuning());
    REQUIRE(swung.swingAt(3) == tripletSwing);
    REQUIRE(voicedPattern(marked, g, RhythmVoice::OneNote, RhythmFeel::Straight, standardTuning()).swingAt(0)
            == model::straightSwing);
    const std::vector<theory::StringFret> line = rhythmLine(g, RhythmVoice::Scale, standardTuning());
    const std::vector<theory::StringFret> walked = positionsOf(scale);
    // bar 1: q e e h~ = steps 0 1 2 3; bar 2: q (held = 3) rest h = step 4
    REQUIRE(std::vector(walked.begin(), walked.begin() + 6)
            == std::vector<theory::StringFret>{line[0], line[1], line[2], line[3], line[3], line[4]});
    for (const theory::StringFret &position : walked) {
        REQUIRE(inMajor(g, standardTuning().pitchClassAt(position)));
    }
    // what plays: the tied pair is one long note
    const std::vector<NoteEvent> events = noteEvents(scale);
    REQUIRE(events.size() == walked.size() - 2); // two ties in four bars
    REQUIRE(events[3].offTick - events[3].onTick
            == model::baseTicks(model::Dur::Half) + model::baseTicks(model::Dur::Quarter));
}

TEST_CASE("rhythm: the line turns at its ends without repeating the turning note")
{
    // sixteen notes over a four-note chord line: 0 1 2 3 2 1 0 1 2 3 ...
    model::ScoreSpec spec;
    const model::MeasureSpec eighths{std::vector<model::BeatSpec>(8, model::BeatSpec{model::Dur::Eighth, {{3, 2}}})};
    spec.measures = {eighths, eighths};
    model::IdGenerator ids = model::IdGenerator::seeded(1);
    const model::Score pattern = model::buildScore(spec, ids);
    const std::vector<theory::StringFret> line = rhythmLine(0, RhythmVoice::ChordTone, standardTuning());
    const std::vector<theory::StringFret> walked =
        positionsOf(voicedPattern(pattern, 0, RhythmVoice::ChordTone, RhythmFeel::Straight, standardTuning()));
    const std::size_t top = line.size() - 1;
    REQUIRE(walked[top] == line[top]);
    REQUIRE(walked[top + 1] == line[top - 1]); // back down at once
    REQUIRE(walked[2 * top] == line[0]);
    REQUIRE(walked[(2 * top) + 1] == line[1]); // and up again
}

TEST_CASE("rhythm: staccato and accent are read from Guitar Pro, drawn, kept, and staccato plays short")
{
    std::ifstream file(std::filesystem::path(CC_FIXTURE_DIR) / "score" / "gp-fixture.gpif", std::ios::binary);
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string xml = buffer.str();
    const std::string first = "<Note id=\"0\">";
    const std::string second = "<Note id=\"1\">";
    REQUIRE(xml.contains(first));
    xml.replace(xml.find(first), first.size(), first + "<Accent>1</Accent>"); // staccato
    xml.replace(xml.find(second), second.size(), second + "<Accent>9</Accent>"); // staccato and accent
    model::IdGenerator ids = model::IdGenerator::seeded(1);
    const Result<score::ScoreImport> imported = score::importGpifData(xml, "fixture.gpif", ids);
    REQUIRE(imported);
    std::vector<const model::Beat *> sounding;
    for (const model::Beat &beat : imported->score.measures.front().beats) {
        if (!beat.rest) {
            sounding.push_back(&beat);
        }
    }
    REQUIRE(sounding[0]->staccato);
    REQUIRE_FALSE(sounding[0]->accent);
    REQUIRE(sounding[1]->staccato);
    REQUIRE(sounding[1]->accent);
    REQUIRE_FALSE(sounding[2]->staccato);

    // drawn on the staff, not in the TAB
    const std::string notation = score::writeMei(imported->score, score::MeiOptions{.notationOnly = true});
    REQUIRE(countOf(notation, "artic=\"stacc\"") == 2);
    REQUIRE(countOf(notation, "artic=\"acc\"") == 1);
    REQUIRE_FALSE(score::writeMei(imported->score, score::MeiOptions{.tabOnly = true}).contains("artic=\"stacc\""));

    // kept in the score's own JSON
    const nlohmann::json saved = project::scoreToJson(imported->score);
    const Result<model::Score> again = project::scoreFromJson(saved, "x");
    REQUIRE(again);
    REQUIRE(project::scoreToJson(*again) == saved);
    REQUIRE(saved.dump().contains("\"staccato\":true"));
    REQUIRE(saved.dump().contains("\"accent\":true"));

    // a staccato note sounds half its length. The fixture is written with a triplet feel, which the sound follows
    // since 2026-12-16: its first eighth, on the beat, lasts two thirds of the beat, and half of that sounds.
    REQUIRE(imported->score.swingAt(0) == tripletSwing);
    const NoteEvent swungFirst = noteEvents(imported->score)[0];
    REQUIRE(swungFirst.offTick - swungFirst.onTick == theory::ticksPerQuarter / 3);
    model::Score straight = imported->score;
    straight.initialSwingRatio = model::straightSwing;
    for (model::Measure &measure : straight.measures) {
        measure.swingRatio.reset();
    }
    const std::vector<NoteEvent> events = noteEvents(straight);
    REQUIRE(events[0].offTick - events[0].onTick == sounding[0]->ticks() / 2);
    REQUIRE(events[2].offTick - events[2].onTick == sounding[2]->ticks());
}

TEST_CASE("rhythm: picked patterns are played alone, in the page's order, and ticks map both ways")
{
    // user 2026-12-16: one pattern, a run of them, any of them (rhythm.md section 19)
    using model::Dur;
    const theory::StringFret a{3, 2};
    const model::MeasureSpec bar{{{Dur::Whole, {a}}}};
    model::ScoreSpec spec;
    spec.measures = {bar, bar, bar, bar, bar, bar, bar, bar}; // four patterns of two bars
    model::IdGenerator ids = model::IdGenerator::seeded(5);
    model::Score page = model::buildScore(spec, ids);
    page.sections = {model::Section{"p-1", 0, "1", {}},
                     model::Section{"p-2", 2, "2", {}},
                     model::Section{"p-3", 4, "3", {}},
                     model::Section{"p-4", 6, "4", {}}};
    page.measures[4].swingRatio = tripletSwing; // patterns 3 and 4 are swung
    constexpr model::Tick barTicks = 4 * theory::ticksPerQuarter;

    const PickedPlay one = pickedPlay(page, {"2"});
    REQUIRE(one.score.measures.size() == 2);
    REQUIRE(one.score.sections.size() == 1);
    REQUIRE(one.score.sections[0].startMeasure == 0);
    REQUIRE(one.score.measures[0].id == page.measures[2].id);
    REQUIRE(one.measures == std::vector<std::size_t>{2, 3});
    REQUIRE(one.spans.size() == 1);
    REQUIRE(shownTickOf(one.spans, 0) == 2 * barTicks);
    REQUIRE(shownTickOf(one.spans, barTicks + 5) == (3 * barTicks) + 5);
    REQUIRE(playTickOf(one.spans, (3 * barTicks) + 5) == barTicks + 5);
    REQUIRE(playTickOf(one.spans, 0) == 0); // before it: its start
    REQUIRE(playTickOf(one.spans, 7 * barTicks) == 0); // after it: round to the start

    const PickedPlay run = pickedPlay(page, {"2", "3"}); // neighbours: one span, and the swing comes along
    REQUIRE(run.spans.size() == 1);
    REQUIRE(run.spans[0].length == 4 * barTicks);
    REQUIRE(run.score.swingAt(1) == model::straightSwing);
    REQUIRE(run.score.swingAt(2) == tripletSwing);

    const PickedPlay apart = pickedPlay(page, {"1", "4"});
    REQUIRE(apart.spans.size() == 2);
    REQUIRE(apart.score.initialSwingRatio == model::straightSwing);
    REQUIRE(apart.score.swingAt(3) == tripletSwing);
    REQUIRE(shownTickOf(apart.spans, 2 * barTicks) == 6 * barTicks); // the line jumps from pattern 1 to 4
    REQUIRE(playTickOf(apart.spans, 3 * barTicks) == 2 * barTicks); // a bar of pattern 2: on to pattern 4
    REQUIRE(pickedPlay(page, {"3"}).score.initialSwingRatio == tripletSwing);

    // a block of bars, whatever the sections: bars 3 to 5 (0-based), the swing that holds at its start with it
    const PickedPlay block = blockPlay(page, 3, 5);
    REQUIRE(block.score.measures.size() == 3);
    REQUIRE(block.measures == std::vector<std::size_t>{3, 4, 5});
    REQUIRE(block.spans.size() == 1);
    REQUIRE(block.spans[0].shownStart == 3 * barTicks);
    REQUIRE(block.score.initialSwingRatio == model::straightSwing);
    REQUIRE(block.score.swingAt(1) == tripletSwing); // the change at the page's bar 4 is still on that bar
    REQUIRE(blockPlay(page, 5, 6).score.initialSwingRatio == tripletSwing);
    REQUIRE(blockPlay(page, 5, 6).score.measures.front().swingRatio == std::nullopt);
    REQUIRE(blockPlay(page, 6, 99).score.measures.empty());
    REQUIRE(blockPlay(page, 5, 4).score.measures.empty());

    REQUIRE(pickedPlay(page, {"9"}).score.measures.empty());
    REQUIRE(shownTickOf({}, 77) == 77);
    REQUIRE(playTickOf({}, 77) == 77);
}

TEST_CASE("rhythm folder: a page registered as rhythms comes back as patterns, apart from the licks")
{
    const auto folder = std::filesystem::temp_directory_path() / "copycoach-tests" / "rhythms";
    std::filesystem::remove_all(folder);
    const auto fixture = std::filesystem::path(CC_FIXTURE_DIR) / "score" / "gp-fixture.gp";
    const Result<std::vector<Lick>> registered = registerLickFile(folder, fixture, "2026-12-15", PhraseKind::Rhythm);
    REQUIRE(registered);
    // the fixture marks no bar's first beat: its four bars are one pattern (as licks they are two phrases); the
    // text that stands later in its first bar still names it
    REQUIRE(registered->size() == 1);
    REQUIRE(registered->front().name == "Lick 1");
    REQUIRE(registered->front().genre == "CopyCoach fixture");
    REQUIRE(registered->front().score.measures.size() == 4);
    const LickList list = loadLicks(folder);
    REQUIRE(list.errors.empty());
    REQUIRE(list.licks.size() == 1);
    REQUIRE(project::scoreToJson(list.licks.front().score) == project::scoreToJson(registered->front().score));
    std::filesystem::remove_all(folder);
}
