// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QWidget>

#include <vector>

class QToolButton;

// The module segment at the toolbar's left (user 2026-11-29, 흐름 2: where the workspace buttons were): one
// exclusive button per module with its practised time, "운지 미정" for the module on hold. Replaces the tab bar
// that sat above the fretboard.
namespace cc::ui
{

class RoutineSession;
class RoutineTimerController;
class Theme;

class ModuleBar final : public QWidget
{
    Q_OBJECT
public:
    ModuleBar(const Theme &theme, RoutineSession &session, RoutineTimerController &timer, QWidget *parent = nullptr);

    [[nodiscard]] const std::vector<QToolButton *> &buttons() const;

private:
    void refreshText();
    void syncChecked();
    [[nodiscard]] QString textFor(int index) const;

    const Theme *m_theme;
    RoutineSession *m_session;
    RoutineTimerController *m_timer;
    std::vector<QToolButton *> m_buttons;
};

} // namespace cc::ui
