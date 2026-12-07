// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QWidget>

class QLabel;

// The head row over the board (design review 10, user 2026-12-06 "중앙 상단에 현재 진행중인 항목만"): the current
// module, the key being played and its mode ("쉘 + 드롭 2 · C 다이어토닉 루프"; module 01 names its scale mode,
// "스케일 · C 도리안") on the left — the one place this is said (user 2026-12-06 evening, out of the inspector) —
// and the segment's elapsed time against its length ("03:20 / 10:00") on the right. Choosing a module is the 오늘 할 것
// dock's job; this row only says where the practice is. Replaces the toolbar's module segment (ModuleBar, 2026-11-29 to
// 2026-12-06).
namespace cc::ui
{

class RoutineSession;
class RoutineTimerController;
class Theme;

class ModuleHead final : public QWidget
{
    Q_OBJECT
public:
    ModuleHead(const Theme &theme, RoutineSession &session, RoutineTimerController &timer, QWidget *parent = nullptr);

    [[nodiscard]] QString moduleText() const;
    [[nodiscard]] QString timeText() const;

private:
    void sync();

    const Theme *m_theme;
    RoutineSession *m_session;
    RoutineTimerController *m_timer;
    QLabel *m_module; // "쉘 + 드롭 2 · C 다이어토닉 루프", Subtitle (no number, no "2 / 3": user 2026-12-06)
    QLabel *m_time; // "03:20 / 10:00", tabular Body
};

} // namespace cc::ui
