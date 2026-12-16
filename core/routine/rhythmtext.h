// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/error.h"
#include "core/routine/lick.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

// The rhythm patterns the app ships (docs/features/rhythm.md section 16): pages of text under <data>/rhythms, read
// at start so the rhythm module has its patterns without the user registering anything (user 2026-12-15). A page
// is a topic with its numbered patterns, one a line, and it is practised as a page (user 2026-12-16):
//
//     chapter: 기본 리듬
//     title: 8분음표
//     meter: 4/4
//     31: q e e h | q e e h | q e e h | q e e h
//
// Tokens: w h q e s = whole, half, quarter, eighth, sixteenth; "." after = dotted; "r" before = rest; "'" after =
// staccato; ">" before = accent; "~" after = tied to the next note; 3(e e e) = that many in the time of the next
// lower power of two (a triplet). "|" parts the bars, and every bar must add up to the meter.
namespace cc::routine
{

/// What a built-in page's id starts with ("builtin-31": the page that begins at 31); a registered one's id is a UUID.
constexpr std::string_view builtInRhythmPrefix = "builtin-";

struct RhythmPage { // NOLINT(bugprone-exception-escape) plain aggregate
    std::string chapter;
    std::string title;
    std::vector<Lick> patterns; // name = the number, genre = the title, source = the chapter; all on one pitch
};

/// Parses one page. A line that is neither a header nor a pattern, a token it does not know, or a bar that does
/// not add up to the meter is FileCorrupt, naming the line. `path` only names the page in errors.
Result<RhythmPage> parseRhythmPage(std::string_view text, const std::filesystem::path &path);

/// The page as one thing to practise: its patterns one after the other, each starting a section that carries the
/// pattern's number (the score then shows the number and a pattern stands on a line of its own). id = the prefix
/// and the first number, name = the topic, genre = the chapter, source = the numbers ("31~40"). A page without
/// patterns gives a lick without bars.
Lick rhythmPageLick(RhythmPage page);

struct BuiltInRhythms { // NOLINT(bugprone-exception-escape) plain aggregate
    std::vector<Lick> pages; // in file-name order: one page, one lick (rhythmPageLick)
    std::vector<Error> errors; // a page that would not parse: left out, the rest still come
};

/// Every *.txt of the folder; a folder that is not there is an empty list.
BuiltInRhythms loadBuiltInRhythms(const std::filesystem::path &folder);

/// True for a page that came with the app: it is not the user's to rename or remove.
bool isBuiltInRhythm(const Lick &pattern);

} // namespace cc::routine
