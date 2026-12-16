// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/model/score.h"
#include "core/theory/pitch.h"
#include "core/theory/tuning.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

// Routine module 07 "rhythm" (docs/features/rhythm.md): a pattern of note lengths, rests and ties that the user
// registered, played in the key being practised. The pattern says when; this says which note. The three ways are
// the steps a rhythm method gives a guitarist: on one note, up and down a scale, through the notes of a chord.
namespace cc::routine
{

/// What "swing" is here: the first of a pair of eighths takes two thirds of the beat (the triplet feel).
constexpr double tripletSwing = 2.0 / 3.0;

enum class RhythmFeel : std::uint8_t {
    Written, // as the pattern itself is marked (a page of the app's: pattern by pattern)
    Straight, // every pattern straight, whatever it is marked
    Swing, // every pattern swung
};

enum class RhythmVoice : std::uint8_t {
    OneNote, // the key's tonic, every time
    Scale, // the major scale in one position, up from the tonic and back
    ChordTone, // the I chord's 1 3 5 7 in that position, up and back
};

/// The positions a voice walks, low to high, starting on the tonic: the major scale's vertical position with its
/// root on string 5, the notes below that root left out.
std::vector<theory::StringFret> rhythmLine(theory::PitchClass major, RhythmVoice voice, const theory::Tuning &tuning);

/// The pattern with a note on every beat that sounds: the voice's line, one step a note, turning at either end
/// without repeating the turning note. A beat the one before ties into holds that beat's note. Rests, lengths,
/// ties, staccato and accents are the pattern's own. A score in sections (a page of patterns) starts the line again
/// at every section. The key signature is the major key's. `feel` Written keeps the swing the pattern's score
/// carries; the other two play every bar straight or swung. The notation stays as written either way.
model::Score voicedPattern(const model::Score &pattern,
                           theory::PitchClass major,
                           RhythmVoice voice,
                           RhythmFeel feel,
                           const theory::Tuning &tuning);

/// A stretch of what is played, and where it stands in the page it was taken from.
struct PlaySpan {
    model::Tick playStart = 0;
    model::Tick shownStart = 0;
    model::Tick length = 0;
};

/// What is played when only some patterns of a page are picked (docs/features/rhythm.md section 19).
struct PickedPlay { // NOLINT(bugprone-exception-escape) plain aggregate
    model::Score score; // the picked patterns' bars, joined
    std::vector<PlaySpan> spans; // in play order; neighbours in the page are one span
    std::vector<std::size_t> measures; // for each played bar, its index in the page
};

/// `page` is a score in sections, one a pattern; `picked` names sections by their letter (the pattern's number).
/// The picked sections' bars in the page's order, each still a section, every bar with the swing it has in the
/// page. Nothing picked that the page has: no bars.
PickedPlay pickedPlay(const model::Score &page, const std::set<std::string> &picked);

/// A block of bars as what is played: bars `first` to `last` of any score (a selection dragged on the score, like
/// Guitar Pro's; user 2026-12-16), starting with the meter, key, tempo and swing in force at `first`. An empty
/// play when the range is not in the score.
PickedPlay blockPlay(const model::Score &score, std::size_t first, std::size_t last);

/// Where a tick of the played score stands in the page, and the other way round. A page tick inside a pattern that
/// is not played answers the start of the next one that is (the first one after the last). No spans: the tick.
model::Tick shownTickOf(const std::vector<PlaySpan> &spans, model::Tick playTick);
model::Tick playTickOf(const std::vector<PlaySpan> &spans, model::Tick shownTick);

} // namespace cc::routine
