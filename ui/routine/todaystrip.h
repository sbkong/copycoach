// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/theory/weekdayplan.h"

#include <QWidget>

class QAction;
class QHBoxLayout;
class QLabel;
class QToolButton;

// The "오늘" row above the module tabs (user 2026-11-28, mockup G): today's plan ("토요일 · 복습 · 키 C · F"),
// a button that puts the plan back while the session strays from it (routine.today.reassign), and the routine
// timer (start / pause with the remaining time, reset). Everything about today and its clock is this one row.
namespace cc::ui
{

class RoutineSession;
class RoutineTimerController;
class Theme;

struct TimerActions {
    QAction *toggle; // routine.timer.toggle
    QAction *reset; // routine.timer.reset
};

class TodayStrip final : public QWidget
{
    Q_OBJECT
public:
    TodayStrip(const Theme &theme,
               RoutineSession &session,
               RoutineTimerController &timer,
               TimerActions actions,
               QWidget *parent = nullptr);

signals:
    void reassignRequested();

private:
    void addToday(QHBoxLayout *into);
    void addTimer(QHBoxLayout *into, TimerActions actions);
    void sync();
    void syncTimer();
    [[nodiscard]] bool followsPlan(const theory::WeekdayPlan &plan) const;

    const Theme *m_theme;
    RoutineSession *m_session;
    RoutineTimerController *m_timer;
    QLabel *m_today;
    QToolButton *m_reassign;
    QToolButton *m_timerButton;
    QToolButton *m_resetButton;
};

} // namespace cc::ui
