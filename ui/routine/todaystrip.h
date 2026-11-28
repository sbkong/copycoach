// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/theory/weekdayplan.h"

#include <QWidget>

class QLabel;
class QToolButton;

// One line under the instrument panel, above the timeline dock (user 2026-11-28): today's routine from the
// weekday plan ("토요일 · 복습 · 키 C · F") and, only while the session strays from it, a button that puts
// the plan back (routine.today.reassign).
namespace cc::ui
{

class RoutineSession;
class Theme;

class TodayStrip final : public QWidget
{
    Q_OBJECT
public:
    TodayStrip(const Theme &theme, RoutineSession &session, QWidget *parent = nullptr);

signals:
    void reassignRequested();

private:
    void sync();
    [[nodiscard]] bool followsPlan(const theory::WeekdayPlan &plan) const;

    RoutineSession *m_session;
    QLabel *m_today;
    QToolButton *m_reassign;
};

} // namespace cc::ui
