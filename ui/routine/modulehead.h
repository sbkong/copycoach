// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QWidget>

class QAction;
class QLabel;
class QToolButton;

// The head row over the board (design review 10, user 2026-12-06 "중앙 상단에 현재 진행중인 항목만"): the current
// module, the key being played and its mode ("쉘 + 드롭 2 · C 다이어토닉 루프"; module 01 names its scale mode,
// "스케일 · C 도리안") on the left — the one place this is said (user 2026-12-06 evening, out of the inspector) —
// and the practice timer ("03:20 / 10:00", a click starts or pauses it, 재설정 beside it) on the right (user
// 2026-12-07: moved here from the playback tray, where it sat among the audio transport it has nothing to do with).
// Choosing a module is the 오늘 할 것 dock's job; this row only says where the practice is. Replaces the toolbar's
// module segment (ModuleBar, 2026-11-29 to 2026-12-06).
namespace cc::ui
{

class RoutineSession;
class RoutineTimerController;
class Theme;

class ModuleHead final : public QWidget
{
    Q_OBJECT
public:
    /// The practice-timer actions, so the module head's toggle and 재설정 trigger the registry (the single source).
    struct TimerActions {
        QAction *toggle = nullptr; // routine.timer.toggle
        QAction *reset = nullptr; // routine.timer.reset
    };
    ModuleHead(const Theme &theme,
               RoutineSession &session,
               RoutineTimerController &timer,
               TimerActions actions,
               QWidget *parent = nullptr);

    [[nodiscard]] QString moduleText() const;
    [[nodiscard]] QString timeText() const;

private:
    void sync();
    void buildTimer(const Theme &theme, TimerActions actions);

    const Theme *m_theme;
    RoutineSession *m_session;
    RoutineTimerController *m_timer;
    QLabel *m_module; // "쉘 + 드롭 2 · C 다이어토닉 루프", Subtitle (no number, no "2 / 3": user 2026-12-06)
    QToolButton *m_time; // "03:20 / 10:00": the practice timer, a click starts / pauses
    QToolButton *m_reset;
};

} // namespace cc::ui
