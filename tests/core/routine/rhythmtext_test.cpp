// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// The rhythm pages the app ships (docs/features/rhythm.md section 16): the text they are written in, and the pages
// under data/rhythms themselves.
#include "core/model/duration.h"
#include "core/routine/rhythm.h"
#include "core/routine/rhythmtext.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

using namespace cc;
using namespace cc::routine;

namespace
{

Result<RhythmPage> parsed(const std::string &text)
{
    return parseRhythmPage(text, "test.txt");
}

} // namespace

TEST_CASE("rhythm text: a page is a topic with numbered patterns of bars")
{
    const Result<RhythmPage> page = parsed(
        "# a remark\n"
        "chapter: Basics\n"
        "title: Eighths\n"
        "meter: 4/4\n"
        "\n"
        "7: q e e h | rq q' >q q~ | q h. | w\n"
        "8: h h | h h\n");
    REQUIRE(page);
    REQUIRE(page->chapter == "Basics");
    REQUIRE(page->title == "Eighths");
    REQUIRE(page->patterns.size() == 2);
    const Lick &seven = page->patterns[0];
    REQUIRE(seven.id == "builtin-7");
    REQUIRE(isBuiltInRhythm(seven));
    REQUIRE(seven.name == "7");
    REQUIRE(seven.genre == "Eighths");
    REQUIRE(seven.source == "Basics");
    REQUIRE(seven.score.measures.size() == 4);
    REQUIRE(page->patterns[1].score.measures.size() == 2);
    REQUIRE(seven.score.initialTimeSig == model::TimeSignature{4, 4});

    const auto &first = seven.score.measures[0].beats;
    REQUIRE(first.size() == 4);
    REQUIRE(first[0].dur == model::Dur::Quarter);
    REQUIRE(first[1].dur == model::Dur::Eighth);
    REQUIRE(first[1].tick == model::baseTicks(model::Dur::Quarter));
    REQUIRE(first[3].dur == model::Dur::Half);
    REQUIRE(first[0].notes.size() == 1); // one pitch for the whole page
    REQUIRE(first[0].notes.front().string == first[3].notes.front().string);

    const auto &second = seven.score.measures[1].beats; // rq q' >q q~
    REQUIRE(second[0].rest);
    REQUIRE(second[0].notes.empty());
    REQUIRE(second[1].staccato);
    REQUIRE_FALSE(second[1].accent);
    REQUIRE(second[2].accent);
    REQUIRE(second[3].notes.front().tieToNext);
    REQUIRE_FALSE(second[2].notes.front().tieToNext);
    REQUIRE(seven.score.measures[2].beats[1].dots == 1); // h.
}

TEST_CASE("rhythm text: tuplets, sixteenths and other meters add up")
{
    const Result<RhythmPage> triplets = parsed("meter: 4/4\n1: 3(e e e) q 3(q q q)\n2: s s s s e. s h\n");
    REQUIRE(triplets);
    const auto &beats = triplets->patterns[0].score.measures[0].beats;
    REQUIRE(beats.size() == 7);
    REQUIRE(beats[0].tuplet.has_value());
    REQUIRE(beats[0].tuplet->num == 3);
    REQUIRE(beats[0].tuplet->numbase == 2);
    REQUIRE_FALSE(beats[3].tuplet.has_value()); // the quarter between the two groups
    REQUIRE(beats[4].tuplet.has_value());
    REQUIRE(triplets->patterns[1].score.measures[0].beats[4].dots == 1);

    const Result<RhythmPage> waltz = parsed("meter: 3/4\n1: h. | q q q\n");
    REQUIRE(waltz);
    REQUIRE(waltz->patterns[0].score.initialTimeSig == model::TimeSignature{3, 4});
    REQUIRE(parsed("meter: 6/8\n1: q. q.\n"));

    // triple time: four eighths or two eighths in the time of three, four quarters in a bar of three
    const Result<RhythmPage> compound = parsed("meter: 6/8\n1: e e e 4(e e e e) | 2(e e) q.\n");
    REQUIRE(compound);
    const std::optional<model::Tuplet> four = compound->patterns[0].score.measures[0].beats[3].tuplet;
    REQUIRE(four.has_value());
    REQUIRE(four->num == 4);
    REQUIRE(four->numbase == 3);
    const std::optional<model::Tuplet> two = compound->patterns[0].score.measures[1].beats[0].tuplet;
    REQUIRE(two.has_value());
    REQUIRE(two->num == 2);
    REQUIRE(two->numbase == 3);
    REQUIRE(parsed("meter: 3/4\n1: 4(q q q q)\n"));
}

TEST_CASE("rhythm text: a line that is not read stops the page and names itself")
{
    const auto lineOf = [](const std::string &text) {
        const Result<RhythmPage> page = parsed(text);
        REQUIRE_FALSE(page);
        REQUIRE(page.error().code == ErrorCode::FileCorrupt);
        return page.error().detail;
    };
    REQUIRE(lineOf("title: x\n1: q q q\n").contains("line 2")); // three quarters in 4/4
    REQUIRE(lineOf("1: q q q q q\n").contains("line 1")); // five
    REQUIRE(lineOf("1: q x q q\n").contains("line 1")); // an unknown letter
    REQUIRE(lineOf("1: rq' q q q\n").contains("line 1")); // a staccato rest
    REQUIRE(lineOf("1: 3(e e q q q\n").contains("line 1")); // a tuplet left open
    REQUIRE(lineOf("1: q q q q | | h h\n").contains("line 1")); // an empty bar
    REQUIRE(lineOf("meter: 4/3\n").contains("line 1"));
    REQUIRE(lineOf("composer: someone\n").contains("line 1")); // a header the page does not know
    REQUIRE(lineOf("just words\n").contains("line 1"));
    REQUIRE(parsed("")->patterns.empty()); // nothing is not an error
}

TEST_CASE("rhythm text: a page is one thing to practise, its patterns in sections under their numbers")
{
    // user 2026-12-16: a page at a time, named by its topic, not four bars under a number
    Result<RhythmPage> read = parsed("chapter: Basics\ntitle: Quarters\n31: q q q q | h h\n32: w\n33: h h | w | w\n");
    REQUIRE(read);
    const Lick page = rhythmPageLick(std::move(*read));
    REQUIRE(page.id == "builtin-31");
    REQUIRE(page.name == "Quarters");
    REQUIRE(page.genre == "Basics");
    REQUIRE(page.source == "31~33");
    REQUIRE(isBuiltInRhythm(page));
    REQUIRE(page.score.tracks.size() == 1);
    REQUIRE(page.score.measures.size() == 6);
    REQUIRE(page.score.sections.size() == 3);
    REQUIRE(page.score.sections[1].startMeasure == 2);
    REQUIRE(page.score.sections[1].letter == "32");
    REQUIRE(page.score.sections[2].startMeasure == 3);
    std::set<std::string> ids; // bars, beats and notes keep ids of their own across the patterns
    for (const model::Measure &measure : page.score.measures) {
        REQUIRE(ids.insert(measure.id).second);
        for (const model::Beat &beat : measure.beats) {
            REQUIRE(ids.insert(beat.id).second);
        }
    }
    REQUIRE(rhythmPageLick(RhythmPage{}).score.measures.empty());
    Result<RhythmPage> single = parsed("7: w\n"); // no title: the number names it
    REQUIRE(single);
    const Lick alone = rhythmPageLick(std::move(*single));
    REQUIRE(alone.name == "7");
    REQUIRE(alone.source == "7");
}

TEST_CASE("rhythm text: a feel mark holds until the next one, and the page carries it bar by bar")
{
    // user 2026-12-16: straight or swing as the patterns are marked; a mark stands at some patterns only
    Result<RhythmPage> read = parsed("feel: 2 swing, 4 straight, 5 both\n1: w\n2: w | w\n3: w\n4: w\n5: w\n");
    REQUIRE(read);
    const auto swung = [&read](std::size_t pattern) {
        return read->patterns[pattern].score.initialSwingRatio == tripletSwing;
    };
    REQUIRE(swung(0)); // before the first mark: the first mark's
    REQUIRE(swung(1));
    REQUIRE(swung(2)); // unmarked: still the mark before it
    REQUIRE_FALSE(swung(3));
    REQUIRE_FALSE(swung(4)); // both: straight, the first of the two
    const Lick page = rhythmPageLick(std::move(*read));
    REQUIRE(page.score.measures.size() == 6);
    REQUIRE(page.score.initialSwingRatio == tripletSwing);
    REQUIRE(page.score.swingAt(3) == tripletSwing); // pattern 3
    REQUIRE(page.score.measures[4].swingRatio == model::straightSwing); // pattern 4: where it changes
    REQUIRE_FALSE(page.score.measures[5].swingRatio.has_value());
    REQUIRE(page.score.swingAt(5) == model::straightSwing);

    const Result<RhythmPage> plain = parsed("1: w\n"); // no feel line: straight
    REQUIRE(plain->patterns[0].score.initialSwingRatio == model::straightSwing);
    REQUIRE_FALSE(parsed("feel: 9 swing\n1: w\n")); // a number the page does not have
    REQUIRE_FALSE(parsed("feel: 1 shuffle\n1: w\n"));
    REQUIRE_FALSE(parsed("feel: swing\n1: w\n"));
    REQUIRE_FALSE(parsed("feel:\n1: w\n"));
}

TEST_CASE("rhythm text: every page the app ships is read, and no number comes twice")
{
    const auto folder = std::filesystem::path(CC_DATA_DIR) / "rhythms";
    const BuiltInRhythms shipped = loadBuiltInRhythms(folder);
    std::string problems; // which page, which line
    for (const Error &error : shipped.errors) {
        problems += error.subject + ": " + error.detail + "\n";
    }
    INFO(problems);
    REQUIRE(shipped.errors.empty());
    REQUIRE(shipped.pages.size() >= 100);
    std::set<std::string> ids;
    std::set<std::string> numbers;
    for (const Lick &page : shipped.pages) {
        INFO(page.id);
        REQUIRE(ids.insert(page.id).second);
        REQUIRE_FALSE(page.name.empty()); // every page names its topic
        REQUIRE_FALSE(page.genre.empty()); // and its chapter
        REQUIRE_FALSE(page.score.measures.empty());
        for (const model::Section &pattern : page.score.sections) {
            REQUIRE(numbers.insert(pattern.letter).second);
        }
        const model::Tick bar = model::measureTicks(page.score.initialTimeSig);
        for (const model::Measure &measure : page.score.measures) {
            model::Tick filled = 0;
            for (const model::Beat &beat : measure.beats) {
                filled += beat.ticks();
            }
            REQUIRE(filled == bar);
        }
    }
    REQUIRE(numbers.size() >= 1080);
    // the feels came with the pages: one that is straight throughout, one that is swung, one that changes
    const auto pageOf = [&shipped](const std::string &id) {
        return *std::ranges::find(shipped.pages, id, &Lick::id);
    };
    REQUIRE(pageOf("builtin-1").score.initialSwingRatio == model::straightSwing);
    REQUIRE(pageOf("builtin-341").score.initialSwingRatio == tripletSwing);
    const Lick changing = pageOf("builtin-141");
    REQUIRE(changing.score.initialSwingRatio == model::straightSwing);
    REQUIRE(changing.score.swingAt(changing.score.measures.size() - 1) == tripletSwing);
    REQUIRE(loadBuiltInRhythms(folder / "no-such-folder").pages.empty());
}
