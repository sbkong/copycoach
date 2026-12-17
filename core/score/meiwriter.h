// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/model/score.h"

#include <string>

// The event model -> MEI for Verovio (score-data-path.md section 4): deterministic, whole document each time.
// Every element that a view may need to find carries an xml:id derived from the model id, so geometry comes
// back without a lookup table: m-<measure> · b-<beat> (tabGrp) · bs-<beat> (staff-side chord or rest) ·
// n-<note> (tab) · ns-<note> (staff) · s-<section>. Each track is a staff pair (notation above its TAB) or the
// TAB alone. Swing, articulations and repeats have no MEI yet (playback and editor pieces).
namespace cc::score
{

struct MeiOptions {
    bool tabOnly = false; // one TAB staff per track, no notation staff
    bool notationOnly = false; // the notation staff alone (the routine strip's 음표 view, 2026-11-29)
    bool tempoMark = true; // the routine strip drops it: the transport bar shows the tempo (2026-12-03)
    // One <sb/> before bar 1 and no other break: with Verovio's breaks "encoded" every bar then stays on one
    // system (without any break element Verovio falls back to automatic wrapping). The routine strip.
    bool oneSystem = false;
    // A <sb/> before every section's first bar as well: a page of rhythm patterns, each pattern a system of its
    // own under its number (user 2026-12-16), and no bar numbers beside those. Meant for the same "encoded" breaks.
    bool breakAtSections = false;
    // Off: a section's letter is not drawn, only its name when it has one. The rhythm page: a pattern's number is
    // what the program knows it by, and the user asked for no numbers on the score (2026-12-16).
    bool sectionLetters = true;
    // The clef and the key signature on the first system only; a later system starts without them unless one of
    // them changes there (user 2026-12-17). Written as a type on the scoreDef that our build of Verovio reads
    // (third_party/verovio-patches); upstream Verovio would ignore it and draw both on every system.
    bool signaturesOnFirstSystemOnly = false;
    // TAB staff size as a percent of Verovio's own (whose lines sit 1.75 notation spaces apart so the fret
    // numbers fit; 0 = unchanged), and whether the TAB carries rhythm stems (tabDurSym + beams). The routine
    // strip: 75 and none, like Guitar Pro's plain TAB (user 2026-12-03).
    int tabScalePercent = 0;
    bool tabRhythm = true;
};

std::string writeMei(const model::Score &score, const MeiOptions &options = {});

/// Staff number (1-based, as MEI counts them) of a track's notation staff and TAB staff under these options.
int notationStaffOf(std::size_t track, const MeiOptions &options);
int tabStaffOf(std::size_t track, const MeiOptions &options);

} // namespace cc::score
