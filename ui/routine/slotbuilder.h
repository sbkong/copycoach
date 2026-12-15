// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/model/score.h"
#include "core/routine/state.h"
#include "core/theory/pickstroke.h"
#include "core/theory/rudiment.h"
#include "core/theory/tuning.h"
#include "generated/tokens.h"

#include <QString>

#include <cstdint>
#include <vector>

// Turns the routine state (module, mode, options, key) into the slotList the views show: chord strip chips,
// fretboard dots, timeline cells, and the voicings the sequencer plays. Pure functions over core/theory; the
// generation rules themselves live in docs/spec/routine-spec.md and core/theory.
namespace cc::ui
{

enum class DotKind : std::uint8_t {
    Shell, // circle (chord tone)
    Upper, // diamond (upper structure / tension)
    Scale, // circle, degree-coloured (module 01)
};

struct SlotNote {
    theory::StringFret position;
    QString degreeLabel; // "R", "3", "7", "9" for chords; mode degree "1".."7" for scales
    QString noteName; // flat spelling
    DotKind kind = DotKind::Shell;
    bool isRoot = false;
    theme::Token degreeColor = theme::Token::DegreeRootColor; // colour in degree mode
    bool altered = false; // a shell note outside the key (what a secondary dominant changed): accent outline
    int scaleDegree = 0; // 1..7 for a scale note (module 01), 0 otherwise — for the per-degree colour setting
    bool isAvoid = false; // a modal avoid note (view.avoid-notes: drawn black)
    bool isCharacteristic = false; // the mode's characteristic note (view.avoid-notes: drawn as a diamond)
};

struct Slot {
    QString name; // "Cmaj7", "C 이오니안"
    QString roman; // "Imaj7", "" for scales
    QString rootString; // "6th" / "5th" / ""
    theme::Token chordColor = theme::Token::ChordTonicColor; // colour in chord mode: the chord's function
    std::vector<SlotNote> notes;
    QString upperFour; // module 02 with the upper layer on: what the notes above the root spell (Cmaj9 = C + "Em7")
    bool isScaleRun = false; // played as a run (one note per beat up and down) instead of a chord
    // A rudiment (module 05): one pass of the picking pattern in playing order (a position may come more than once:
    // a pedal note, the way back down) with the stroke of each note. The run is then this pass looped
    // (sequencer.h patternMeasures), not the notes up and down; `notes` holds each position once, for the dots.
    std::vector<theory::StringFret> pattern;
    std::vector<theory::PickStroke> pickStrokes;
    theory::StringCrossing crossing = theory::StringCrossing::Mixed; // what the pass's string changes are
};

/// Slots for the state's module / mode / options in the state's current key. Unknown modules give no slotList.
std::vector<Slot> buildSlots(const routine::RoutineState &state, const theory::Tuning &tuning);

/// Module 06: a lick's slots, one per bar (user 2026-12-12: every position of the phrase at once was too much to
/// practise from, so the board shows the bar being played). `score` is the lick already in the key being
/// practised; a slot's dots are its bar's positions once each, labelled by their degree above `tonic` ("1", "♭3",
/// "♯4" ...). The score itself is played and shown as it is, so the slots carry no run of their own.
std::vector<Slot> lickSlots(const model::Score &score, const QString &name, theory::PitchClass tonic);

/// Chord-mode colour token for a scale degree 1..7: the chord's function, tonic or non-tonic (2026-12-15; a
/// secondary dominant takes chord-secondary-color in shellSlot).
theme::Token chordColorForDegree(int degree);

/// The root display option (view.fretboard-root). What it hides on the fretboard is also left out of playback
/// (routine-spec.md section 1 "playback = the dots that are on").
enum class RootDisplay : std::uint8_t {
    Show,
    Hide,
    Only,
};
RootDisplay rootDisplayOf(const QString &settingValue);
bool noteShown(const SlotNote &note, RootDisplay display);

} // namespace cc::ui
