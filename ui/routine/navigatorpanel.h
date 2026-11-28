// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QWidget>

#include <array>
#include <map>
#include <string>

class QHBoxLayout;
class QLabel;
class QRadioButton;
class QVBoxLayout;

namespace cc::routine
{
struct ModuleDefinition;
}

// Routine navigator dock (components.md section 2.2): module sections with one radio per mode, today's
// assignment, and the per-module progress rows. The checked radio follows the session.
namespace cc::ui
{

class RoutineSession;
class RoutineTimerController;
class Theme;

class NavigatorPanel final : public QWidget
{
    Q_OBJECT
public:
    NavigatorPanel(const Theme &theme,
                   RoutineSession &session,
                   RoutineTimerController &timer,
                   QWidget *parent = nullptr);

private:
    [[nodiscard]] QHBoxLayout *moduleTitleRow();
    void addModule(QVBoxLayout *into, const routine::ModuleDefinition &module);
    void syncSelection();
    void updateToday();
    void buildProgress();
    void updateProgress();

    const Theme *m_theme;
    RoutineSession *m_session;
    QWidget *m_modes; // parent of every mode radio: one exclusive group across all modules
    std::map<std::string, QRadioButton *> m_modeButtons; // "<module>/<mode>" -> radio
    QLabel *m_today;
    RoutineTimerController *m_timer;
    std::array<QLabel *, 4> m_progress{};
};

} // namespace cc::ui
