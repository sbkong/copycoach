// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/routine/rhythmtext.h"

#include "core/io/limits.h"
#include "core/model/duration.h"
#include "core/routine/rhythm.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <optional>
#include <sstream>
#include <utility>

namespace cc::routine
{

namespace
{

constexpr theory::StringFret patternPitch{3, 2}; // every pattern is written on one note: the G string's A
constexpr std::string_view durLetters = "whqes"; // model::Dur::Whole .. Sixteenth, in that order

std::string_view trimmed(std::string_view text)
{
    const auto isSpace = [](char c) {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    };
    while (!text.empty() && isSpace(text.front())) {
        text.remove_prefix(1);
    }
    while (!text.empty() && isSpace(text.back())) {
        text.remove_suffix(1);
    }
    return text;
}

/// A whole number of a few digits, or nullopt.
std::optional<int> numberOf(std::string_view text)
{
    constexpr std::size_t maxDigits = 6;
    if (text.empty() || text.size() > maxDigits) {
        return std::nullopt;
    }
    int value = 0;
    for (const char c : text) {
        if (c < '0' || c > '9') {
            return std::nullopt;
        }
        value = (value * 10) + (c - '0');
    }
    return value;
}

/// "q", "rq", "h.", "q'", ">e", "q~": one beat, or nullopt for anything else.
std::optional<model::Beat> beatOf(std::string_view token, std::optional<model::Tuplet> tuplet)
{
    model::Beat beat;
    beat.tuplet = tuplet;
    if (token.starts_with('>')) {
        beat.accent = true;
        token.remove_prefix(1);
    }
    if (token.starts_with('r')) {
        beat.rest = true;
        token.remove_prefix(1);
    }
    const std::size_t letter = token.empty() ? std::string_view::npos : durLetters.find(token.front());
    if (letter == std::string_view::npos) {
        return std::nullopt;
    }
    beat.dur = static_cast<model::Dur>(letter);
    token.remove_prefix(1);
    while (token.starts_with('.')) {
        ++beat.dots;
        token.remove_prefix(1);
    }
    if (token.starts_with('\'')) {
        beat.staccato = true;
        token.remove_prefix(1);
    }
    const bool tie = token == "~";
    const bool marked = beat.accent || beat.staccato || tie;
    if ((!token.empty() && !tie) || (beat.rest && marked)) {
        return std::nullopt; // something after the token, or a mark on a rest
    }
    if (!beat.rest) {
        beat.notes.push_back(model::Note{{}, patternPitch.string, patternPitch.fret, tie});
    }
    return beat;
}

/// 3 -> 3 in the time of 2, 5 -> 5 in 4, 6 -> 6 in 4: the next lower power of two. 2 and 4 have no such reading;
/// they are the duplet and the quadruplet of triple time, 2 or 4 in the time of 3.
model::Tuplet tupletOf(int count)
{
    if (count == 2 || count == 4) {
        return model::Tuplet{count, 3};
    }
    int base = 1;
    while (base * 2 < count) {
        base *= 2;
    }
    return model::Tuplet{count, base};
}

/// One word of a bar taken apart: "3(e" opens a tuplet of three, "e)" closes the open one.
struct Word {
    std::optional<int> opens; // the tuplet's count
    std::string_view token;
    bool closes = false;
    bool bad = false; // "x(e": the count is not a number of two or more
};

Word wordOf(std::string_view text)
{
    Word word{std::nullopt, text};
    if (const std::size_t open = text.find('('); open != std::string_view::npos) {
        word.opens = numberOf(text.substr(0, open));
        word.bad = !word.opens || *word.opens < 2;
        word.token = text.substr(open + 1);
    }
    if (word.token.ends_with(')')) {
        word.closes = true;
        word.token.remove_suffix(1);
    }
    return word;
}

/// The beats of a bar; an empty list when a token is not understood.
std::vector<model::Beat> beatsOf(std::string_view bar)
{
    std::vector<model::Beat> beats;
    std::optional<model::Tuplet> tuplet;
    std::istringstream words{std::string(bar)};
    for (std::string text; words >> text;) {
        const Word word = wordOf(text);
        if (word.bad || (word.opens && tuplet) || (word.closes && !word.opens && !tuplet)) {
            return {}; // a tuplet inside a tuplet, or a ")" with nothing open
        }
        tuplet = word.opens ? std::optional(tupletOf(*word.opens)) : tuplet;
        const std::optional<model::Beat> beat = beatOf(word.token, tuplet);
        if (!beat) {
            return {};
        }
        beats.push_back(*beat);
        tuplet = word.closes ? std::nullopt : tuplet;
    }
    return tuplet ? std::vector<model::Beat>{} : beats; // a tuplet left open is not a bar
}

/// One bar with its ids and ticks; nullopt when it is not understood or does not fill the meter.
std::optional<model::Measure> measureOf(std::string_view bar, model::TimeSignature meter, model::IdGenerator &ids)
{
    model::Measure measure;
    measure.id = ids.next();
    model::Tick tick = 0;
    for (model::Beat &beat : beatsOf(bar)) {
        beat.id = ids.next();
        beat.tick = tick;
        for (model::Note &note : beat.notes) {
            note.id = ids.next();
        }
        tick += beat.ticks();
        measure.beats.push_back(std::move(beat));
    }
    const bool fills = !measure.beats.empty() && tick == model::measureTicks(meter);
    return fills ? std::optional(std::move(measure)) : std::nullopt;
}

/// The pattern's bars as a score on one pitch; nullopt when a bar is not understood or does not fill the meter.
std::optional<model::Score> scoreOf(std::string_view bars, model::TimeSignature meter, model::IdGenerator &ids)
{
    model::Score score;
    score.tracks.push_back(model::Track{ids.next(), {}, theory::Tuning::standardSix(), model::TrackRole::Other});
    score.initialTimeSig = meter;
    std::istringstream parts{std::string(bars)};
    for (std::string bar; std::getline(parts, bar, '|');) {
        std::optional<model::Measure> measure = measureOf(bar, meter, ids);
        if (!measure || score.measures.size() >= io::maxMeasures) {
            return std::nullopt;
        }
        score.measures.push_back(std::move(*measure));
    }
    return score.measures.empty() ? std::nullopt : std::optional(std::move(score));
}

std::optional<model::TimeSignature> meterOf(std::string_view text)
{
    const std::size_t slash = text.find('/');
    if (slash == std::string_view::npos) {
        return std::nullopt;
    }
    const std::optional<int> count = numberOf(trimmed(text.substr(0, slash)));
    const std::optional<int> unit = numberOf(trimmed(text.substr(slash + 1)));
    const bool usable = count && unit && *count >= 1 && *count <= 32 && (*unit == 2 || *unit == 4 || *unit == 8);
    return usable ? std::optional(model::TimeSignature{*count, *unit}) : std::nullopt;
}

/// A pattern's number and whether it is marked to be swung.
using FeelMark = std::pair<int, bool>;

/// "31 both, 36 swing" as marks; an empty list when a part is not a number and one of the three words.
std::vector<FeelMark> feelMarksOf(std::string_view value)
{
    std::vector<FeelMark> marks;
    std::istringstream parts{std::string(value)};
    for (std::string part; std::getline(parts, part, ',');) {
        const std::string_view mark = trimmed(part);
        const std::size_t space = mark.find(' ');
        const std::optional<int> number = numberOf(mark.substr(0, space));
        const std::string_view word =
            space == std::string_view::npos ? std::string_view() : trimmed(mark.substr(space));
        if (!number || (word != "straight" && word != "swing" && word != "both")) {
            return {};
        }
        marks.emplace_back(*number, word == "swing"); // "both": either way, and straight is the first of the two
    }
    return marks;
}

/// Gives every pattern its feel as its score's swing ratio: a mark holds from its pattern to the next mark, the
/// patterns before the first mark take the first one's. False when a mark names a number the page does not have.
bool applyFeels(std::vector<Lick> &patterns, const std::vector<FeelMark> &marks)
{
    if (marks.empty()) {
        return true;
    }
    for (const FeelMark &mark : marks) {
        if (std::ranges::find(patterns, std::to_string(mark.first), &Lick::name) == patterns.end()) {
            return false;
        }
    }
    bool swing = marks.front().second;
    for (Lick &pattern : patterns) {
        const auto mark = std::ranges::find_if(marks, [&pattern](const FeelMark &candidate) {
            return std::to_string(candidate.first) == pattern.name;
        });
        swing = mark == marks.end() ? swing : mark->second;
        pattern.score.initialSwingRatio = swing ? tripletSwing : model::straightSwing;
    }
    return true;
}

/// The page as it is read, line by line.
struct PageReader {
    RhythmPage page;
    model::TimeSignature meter{4, 4};
    model::IdGenerator ids;
    std::vector<FeelMark> feels;

    /// False when the line is not a header the page knows.
    bool header(std::string_view key, std::string_view value)
    {
        if (key == "chapter") {
            page.chapter = std::string(value).substr(0, io::maxNameBytes);
        } else if (key == "title") {
            page.title = std::string(value).substr(0, io::maxNameBytes);
        } else if (key == "meter") {
            const std::optional<model::TimeSignature> parsed = meterOf(value);
            meter = parsed.value_or(meter);
            return parsed.has_value();
        } else if (key == "feel") {
            feels = feelMarksOf(value);
            return !feels.empty();
        } else {
            return false;
        }
        return true;
    }

    bool pattern(int number, std::string_view bars)
    {
        std::optional<model::Score> score = scoreOf(bars, meter, ids);
        if (!score || page.patterns.size() >= io::maxListItems) {
            return false;
        }
        Lick lick;
        lick.id = std::string(builtInRhythmPrefix) + std::to_string(number);
        lick.name = std::to_string(number);
        lick.key = LickKey{0, false, false};
        lick.score = std::move(*score);
        page.patterns.push_back(std::move(lick));
        return true;
    }
};

} // namespace

Result<RhythmPage> parseRhythmPage(std::string_view text, const std::filesystem::path &path)
{
    PageReader reader;
    std::istringstream lines{std::string(text)};
    int lineNumber = 0;
    for (std::string raw; std::getline(lines, raw);) {
        ++lineNumber;
        const std::string_view line = trimmed(raw);
        if (line.empty() || line.starts_with('#')) {
            continue;
        }
        const std::size_t colon = line.find(':');
        const std::string_view key = trimmed(line.substr(0, colon));
        const std::string_view value =
            colon == std::string_view::npos ? std::string_view() : trimmed(line.substr(colon + 1));
        const std::optional<int> number = numberOf(key);
        const bool read =
            colon != std::string_view::npos && (number ? reader.pattern(*number, value) : reader.header(key, value));
        if (!read) {
            return fail(ErrorCode::FileCorrupt, path.string(), "line " + std::to_string(lineNumber) + " is not read");
        }
    }
    if (!applyFeels(reader.page.patterns, reader.feels)) {
        return fail(ErrorCode::FileCorrupt, path.string(), "feel names a pattern the page does not have");
    }
    for (Lick &pattern : reader.page.patterns) { // the headers may stand anywhere on the page
        pattern.genre = reader.page.title;
        pattern.source = reader.page.chapter;
    }
    return std::move(reader.page);
}

Lick rhythmPageLick(RhythmPage page)
{
    Lick out;
    if (page.patterns.empty()) {
        return out;
    }
    const std::string first = page.patterns.front().name;
    const std::string last = page.patterns.back().name;
    out.id = std::string(builtInRhythmPrefix) + first;
    out.name = page.title.empty() ? first : page.title;
    out.genre = page.chapter;
    out.source = first == last ? first : first + "~" + last;
    out.key = LickKey{0, false, false};
    out.score = page.patterns.front().score; // the track and the meter; the bars follow
    out.score.measures.clear();
    out.score.sections.clear(); // a pattern taken out of a page still carries its own: the page names them anew
    double swing = out.score.initialSwingRatio; // the first pattern's
    for (Lick &pattern : page.patterns) {
        const std::size_t start = out.score.measures.size();
        out.score.sections.push_back(model::Section{"p-" + pattern.name, start, pattern.name, {}});
        std::ranges::move(pattern.score.measures, std::back_inserter(out.score.measures));
        if (pattern.score.initialSwingRatio != swing && start < out.score.measures.size()) {
            swing = pattern.score.initialSwingRatio;
            out.score.measures[start].swingRatio = swing; // from this pattern on, until the next change
        }
    }
    return out;
}

BuiltInRhythms loadBuiltInRhythms(const std::filesystem::path &folder)
{
    BuiltInRhythms out;
    std::error_code ec;
    std::vector<std::filesystem::path> files;
    for (const auto &entry : std::filesystem::directory_iterator(folder, ec)) {
        if (entry.is_regular_file(ec) && entry.path().extension() == ".txt") {
            files.push_back(entry.path());
        }
    }
    std::ranges::sort(files);
    for (const std::filesystem::path &file : files) {
        const std::ifstream in(file, std::ios::binary);
        std::stringstream buffer;
        buffer << in.rdbuf();
        Result<RhythmPage> page = parseRhythmPage(buffer.str(), file);
        if (!page) {
            out.errors.push_back(page.error());
            continue;
        }
        if (!page->patterns.empty()) {
            out.pages.push_back(rhythmPageLick(std::move(*page)));
        }
    }
    return out;
}

bool isBuiltInRhythm(const Lick &pattern)
{
    return pattern.id.starts_with(builtInRhythmPrefix);
}

} // namespace cc::routine
