// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "ui/fretboard/fretboardview.h"
#include "ui/keyboard/keyboardstrip.h"
#include "ui/routine/slotbuilder.h"

#include <QWidget>

class QHBoxLayout;
class QLabel;
class QToolButton;
class QVBoxLayout;

// The instrument panel (ia.md section 1-2, user 2026-11-29 흐름 2): a head row with the current chord, the next
// chord in its colour and the board's view switches (현재/전체 진행 · 라벨 · 색), one line of module help, the
// fretboard, a rule, the keyboard helper strip. The module segment moved to the toolbar, the mode segment to
// the inspector. Builds the fretboard scene from the session (current / selected slot, next-slot preview) and
// the display settings (label, colour, root). Clicks on either instrument ask the shell to sound the note.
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
    /// The head row's small print: roman numeral, root string, the upper four ("Imaj7 · 6번줄 · 윗 4음 Em7").
    [[nodiscard]] QString chordDetail() const;

signals:
    void noteClicked(int midi);

private:
    void connectSources();
    void refresh();
    void applySettings();
    [[nodiscard]] QHBoxLayout *headRow(int edge);
    void addChordLabels(QHBoxLayout *head);
    void addViewSwitches(QHBoxLayout *head);
    void buildBoardToggle(QHBoxLayout *head);
    [[nodiscard]] QHBoxLayout *helpRow(int edge);
    void refreshText();
    void refreshHead(int shownSlot);
    [[nodiscard]] FretboardScene sceneFor(int shownSlot) const;
    void addPreviewDots(FretboardScene &scene, const Slot &next, std::vector<FretDot> &current) const;
    void addWholeProgression(FretboardScene &scene, int shownSlot) const;
    void addFaintDots(FretboardScene &scene, const Slot &slot, const QColor &color) const;
    void addVoiceLeading(FretboardScene &scene, const Slot &from, const Slot &to, const QColor &color) const;
    [[nodiscard]] std::vector<KeyMark> marksFor(int shownSlot) const;
    [[nodiscard]] QColor fillFor(const SlotNote &note, const Slot &slot) const; // on the keyboard: theme colours
    [[nodiscard]] QColor boardFill(const SlotNote &note, const Slot &slot) const; // on the board: its wood's set
    [[nodiscard]] QColor boardColor(theme::Token token) const;
    [[nodiscard]] QString labelFor(const SlotNote &note) const;
    [[nodiscard]] bool showsNote(const SlotNote &note) const;

    const Theme *m_theme;
    Settings *m_settings;
    RoutineSession *m_session;
    FretboardView *m_fretboard;
    KeyboardStrip *m_keyboard;
    QLabel *m_chordName; // "Cmaj7" / "C 이오니안", Subtitle
    QLabel *m_chordDetail; // "Imaj7 · 6번줄 · 윗 4음 Em7", secondary ink
    QLabel *m_nextChord; // "다음 Fmaj7" in that chord's colour (user 2026-11-29: one grey ring was invisible)
    QToolButton *m_boardCurrent = nullptr; // 현재 / 전체 진행 (view.fretboard-whole), user 2026-11-29
    QToolButton *m_boardWhole = nullptr;
    QLabel *m_help; // the module's first sentence; the "?" beside it shows the whole text
    QToolButton *m_helpMore = nullptr;
};

} // namespace cc::ui
