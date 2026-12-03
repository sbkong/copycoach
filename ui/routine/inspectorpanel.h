// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "generated/settingkeys.h"

#include <QWidget>

#include <map>
#include <string>
#include <vector>

class QLabel;
class QToolButton;
class QVBoxLayout;

// Routine inspector dock (components.md section 2.4), top to bottom in the order a practice goes (user
// 2026-11-29, 흐름 2): the module's mode, then its steps (root display, upper structure, drop 2, order ...),
// then the practice keys, then what else to show (the keyboard strip). The board's own display switches
// (label, colour) sit on the board since 2026-11-29.
namespace cc::ui
{

class RoutineSession;
class Settings;
class Theme;

class InspectorPanel final : public QWidget
{
    Q_OBJECT
public:
    InspectorPanel(const Theme &theme, Settings &settings, RoutineSession &session, QWidget *parent = nullptr);

private:
    struct Segment {
        std::vector<QToolButton *> buttons;
        std::vector<std::string> values;
    };

    void refresh();
    void buildModeGroup();
    void buildStepGroup();
    void buildRootSegment(QVBoxLayout *into);
    void addOptionSegment(const std::string &name, const std::vector<std::string> &values);
    void addDrop2Segment();
    void setDrop2(bool on);
    void syncDrop2();
    void buildKeyGrid();
    void buildViewGroup();
    void syncMode();
    void syncRoot();
    void syncOptions();
    void syncKeys();
    struct Choices {
        std::vector<std::string> values;
        std::vector<QString> labels;
    };
    Segment addSegment(QVBoxLayout *into, const QString &title, const QString &help, const Choices &choices);

    const Theme *m_theme;
    Settings *m_settings;
    RoutineSession *m_session;
    QVBoxLayout *m_layout;
    QWidget *m_modeHost; // rebuilt with the module: its modes (hidden with fewer than two)
    QWidget *m_stepsHost; // rebuilt with the mode: root display + the mode's options + drop 2
    QToolButton *m_modeHelp = nullptr; // the 모드 group's "?": its text follows the mode
    std::string m_builtModule; // what the groups were built for: until these change a sync is enough
    std::string m_builtMode;
    Segment m_modes;
    Segment m_root;
    std::map<std::string, Segment> m_options;
    Segment m_drop2; // module 02 only: root hidden + upper on, as one switch (empty elsewhere)
    std::vector<QToolButton *> m_keyButtons;
};

} // namespace cc::ui
