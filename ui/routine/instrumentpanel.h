// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "ui/fretboard/fretboardview.h"
#include "ui/keyboard/keyboardstrip.h"
#include "ui/routine/slotbuilder.h"

#include <QWidget>

// The instrument panel (ia.md section 1-2): the desk, the fretboard over the keyboard helper strip. Since
// design review 10 (N 칠판, 2026-12-06) nothing else: the module head is the shell's row above it, the chord
// names live on the score strip and its balloon, the board's view switches (현재/전체 진행 · 라벨 · 색) in the
// inspector's 보기 group, and the module's help under its item in the 오늘 할 것 dock. Builds the fretboard scene
// from the session (current / selected slot, next-slot preview) and the display settings (label, colour, root).
// Clicks on either instrument ask the shell to sound the note.
namespace cc::ui
{

class RoutineSession;
class Settings;
class Theme;

class InstrumentPanel final : public QWidget
{
    Q_OBJECT
public:
    InstrumentPanel(const Theme &theme, Settings &settings, RoutineSession &session, QWidget *parent = nullptr);

    [[nodiscard]] FretboardView *fretboard() const;
    [[nodiscard]] KeyboardStrip *keyboard() const;

signals:
    void noteClicked(int midi); // a fretboard position: the guitar sound
    void pianoNoteClicked(int midi); // a key of the keyboard strip: the piano sound

private:
    void connectSources();
    void refresh();
    void applySettings();
    [[nodiscard]] FretboardScene sceneFor(int shownSlot) const;
    [[nodiscard]] std::vector<FretDot> slotDots(const Slot &slot) const;
    void addPreviewDots(FretboardScene &scene, const Slot &next, std::vector<FretDot> &current) const;
    void addWholeProgression(FretboardScene &scene, int shownSlot) const;
    void addNextBar(FretboardScene &scene, const Slot &next, const std::vector<FretDot> &current) const;
    [[nodiscard]] std::optional<Slot> wholeLick() const; // every bar's positions as one slot (view.lick-board all)
    void addFaintDots(FretboardScene &scene, const Slot &slot, const QColor &color) const;
    void addVoiceLeading(FretboardScene &scene, const Slot &from, const Slot &to, const QColor &color) const;
    [[nodiscard]] std::vector<KeyMark> marksFor(int shownSlot) const;
    void appendPreviewMarks(std::vector<KeyMark> &marks, const Slot &next, std::vector<theory::Midi> &shown) const;
    [[nodiscard]] theme::Token tokenFor(const SlotNote &note, const Slot &slot) const; // the key picks the set
    [[nodiscard]] QColor boardFill(const SlotNote &note, const Slot &slot) const; // on the board: its wood's set
    [[nodiscard]] QColor boardColor(theme::Token token) const;
    [[nodiscard]] std::optional<QColor> degreeColorOverride(int scaleDegree) const; // view.degree-colors, 1..7
    [[nodiscard]] QString labelFor(const SlotNote &note) const;
    [[nodiscard]] bool showsNote(const SlotNote &note) const;

    const Theme *m_theme;
    Settings *m_settings;
    RoutineSession *m_session;
    FretboardView *m_fretboard;
    KeyboardStrip *m_keyboard;
};

} // namespace cc::ui
