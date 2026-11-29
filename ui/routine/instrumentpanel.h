// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "ui/fretboard/fretboardview.h"
#include "ui/keyboard/keyboardstrip.h"
#include "ui/routine/slotbuilder.h"

#include <QWidget>

#include <string>

namespace cc::routine
{
struct ModuleDefinition;
}

class QHBoxLayout;
class QLabel;
class QTabBar;
class QToolButton;
class QVBoxLayout;

// The instrument panel (ia.md section 1-2): module tabs, the mode segment, fretboard + keyboard helper strip,
// the routine's central widget. Builds the fretboard scene from the session (current / selected slot,
// next-slot preview) and the display settings (label, colour, root). Clicks on either instrument ask the
// shell to sound the note.
namespace cc::ui
{

class RoutineSession;
class RoutineTimerController;
class Settings;
class Theme;

class InstrumentPanel final : public QWidget
{
    Q_OBJECT
public:
    InstrumentPanel(const Theme &theme,
                    Settings &settings,
                    RoutineSession &session,
                    RoutineTimerController &timer,
                    QWidget *parent = nullptr);

    [[nodiscard]] FretboardView *fretboard() const;
    [[nodiscard]] KeyboardStrip *keyboard() const;

signals:
    void noteClicked(int midi);

private:
    void connectSources();
    void refresh();
    void applySettings();
    [[nodiscard]] QHBoxLayout *headerRow(int edge);
    void buildTabs();
    void refreshTabs();
    [[nodiscard]] QString tabTextFor(const routine::ModuleDefinition &module, int index) const;
    void addTextRows(QVBoxLayout *layout, int edge);
    void rebuildModeRow();
    void refreshText();
    void checkModeButton(const QString &name);
    void syncTab();
    [[nodiscard]] FretboardScene sceneFor(int shownSlot) const;
    void addPreviewDots(FretboardScene &scene, const Slot &next, std::vector<FretDot> &current) const;
    void addWholeProgression(FretboardScene &scene, int shownSlot) const;
    void addFaintDots(FretboardScene &scene, const Slot &slot, const QColor &color) const;
    void addVoiceLeading(FretboardScene &scene, const Slot &from, const Slot &to, const QColor &color) const;
    void buildBoardToggle(QHBoxLayout *header);
    [[nodiscard]] std::vector<KeyMark> marksFor(int shownSlot) const;
    [[nodiscard]] QColor fillFor(const SlotNote &note, const Slot &slot) const;
    [[nodiscard]] QString labelFor(const SlotNote &note) const;
    [[nodiscard]] bool showsNote(const SlotNote &note) const;

    const Theme *m_theme;
    Settings *m_settings;
    RoutineSession *m_session;
    RoutineTimerController *m_timer;
    FretboardView *m_fretboard;
    KeyboardStrip *m_keyboard;
    QToolButton *m_keyboardToggle;
    QToolButton *m_boardCurrent = nullptr; // 현재 / 전체 진행 (view.fretboard-whole), user 2026-11-29
    QToolButton *m_boardWhole = nullptr;
    QTabBar *m_tabs; // one tab per module, with its practised time (user 2026-11-28: tabs instead of a dock)
    QLabel *m_help; // what the module is for
    QWidget *m_modeRow; // one exclusive button per mode of the current module (hidden unless it has two or more)
    std::string m_modeRowModule; // the module m_modeRow was built for
    QLabel *m_modeHelp;
};

} // namespace cc::ui
