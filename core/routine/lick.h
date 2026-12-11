// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/model/score.h"
#include "core/score/musicxmlimport.h"
#include "core/theory/pitch.h"

#include <string>
#include <vector>

// A lick: a short phrase the user registered from a file, kept in the app's own lick folder and practised in the
// routine through the twelve keys (docs/features/lick.md). The content is a score, not a rule: module 06 plays what
// the file held, moved to the key being practised.
namespace cc::routine
{

struct LickKey {
    theory::PitchClass tonic = 0;
    bool minor = false;
    bool inferred = true; // estimated from the notes; false once the file's key signature or the user said so
};

struct Lick { // NOLINT(bugprone-exception-escape) plain aggregate; string members may allocate
    std::string id; // UUID v4: the file name in the lick folder, and what the state and the stats refer to
    std::string name;
    std::string genre; // free text, one label; empty = none
    LickKey key;
    std::string source; // the registered file's name, for the user
    std::string file; // the copy kept under <licks>/files, so the original is not needed again
    std::string added; // local day "2026-12-11"
    model::Score score; // one track, starting at its first bar
};

/// Highest fret a transposed lick may use (the board the routine draws: 0..22).
constexpr int maxLickFret = 22;

/// The licks a file holds: every run of bars with notes on the first track, the runs parted by bars of rest
/// (a lesson file carries several phrases). Each gets its own score from its first bar on; its name is the free
/// text standing at that bar ("Plan n° 1"), else the title, numbered when there are several. id, source, file and
/// added are left for the caller.
std::vector<Lick> splitLicks(const score::ScoreImport &imported, const std::string &fallbackTitle);

/// The key signature when the file wrote one (anything but no accidentals in major, which is also what a file
/// that never set a key says); otherwise estimated from the notes, each weighted by its length.
LickKey keyOfLick(const model::Score &score);

/// The lick in the key of `tonic`: every note moved along its own string by the same number of frets, so the
/// fingering keeps its shape. Of the three shifts that give the key (down, up, and the octave between) the smallest
/// one that keeps every note on frets 0 .. maxLickFret is taken; when none does, the notes that fall off the board
/// are fingered again on another string. Chord names move with it.
model::Score transposedLick(const Lick &lick, theory::PitchClass tonic);

/// "G7/B" moved by `semitones`, flats for the black keys; text that does not start with a note name is returned as is.
std::string transposedChordName(const std::string &name, int semitones);

} // namespace cc::routine
