// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "generated/settingkeys.h"

#include <QWidget>

#include <map>
#include <string>
#include <vector>

class QToolButton;
class QVBoxLayout;

// Routine inspector dock (components.md section 2.4): fretboard display segments (label / colour / root), module
// options generated from the mode definition and the 12 practice keys. The selected chord's note list that used
// to follow was dropped 2026-11-27 (user: noise under the keys, in every module).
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

    void buildDisplayGroup();
    void buildDisplaySegment(setting::Key key, const QString &title, const std::string &helpName);
    void buildOptionGroups();
    void clearOptionGroups();
    void addOptionSegment(const std::string &name, const std::vector<std::string> &values);
    void addDrop2Segment();
    void setDrop2(bool on);
    void syncDrop2();
    void buildKeyGrid();
    void syncDisplay();
    void syncOptions();
    void syncKeys();
    Segment addSegment(QVBoxLayout *into,
                       const QString &title,
                       const QString &help,
                       const std::vector<std::string> &values,
                       const std::vector<QString> &labels);

    const Theme *m_theme;
    Settings *m_settings;
    RoutineSession *m_session;
    QVBoxLayout *m_layout;
    QWidget *m_optionsHost;
    std::map<setting::Key, Segment> m_display;
    std::map<std::string, Segment> m_options;
    Segment m_drop2; // module 02 only: root hidden + upper on, as one switch (empty elsewhere)
    std::vector<QToolButton *> m_keyButtons;
};

} // namespace cc::ui
