// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "generated/settingkeys.h"

#include <QWidget>

#include <nlohmann/json.hpp>

#include <vector>

class QHBoxLayout;
class QToolButton;

// One exclusive button group bound to one setting (user 2026-11-29, 흐름 2: the fretboard's display switches
// moved out of the inspector to the board's head, the keyboard switch the other way). Writes the value on a
// click, follows the setting otherwise. One parent widget = one auto-exclusive group.
namespace cc::ui
{

class Settings;
class Theme;

class SettingSegment final : public QWidget
{
    Q_OBJECT
public:
    struct Choice {
        nlohmann::json value;
        QString label;
    };

    struct Spec {
        setting::Key key;
        QString subject; // prefixes each button's accessible name ("라벨 도수"): two segments with 끔/켬 stay apart
        std::vector<Choice> choices;
    };

    SettingSegment(Settings &settings, const Theme &theme, const Spec &spec, QWidget *parent = nullptr);

    [[nodiscard]] const std::vector<QToolButton *> &buttons() const;

private:
    void addChoice(QHBoxLayout *into, const Choice &choice, const QString &subject);
    void sync();

    Settings *m_settings;
    setting::Key m_key;
    std::vector<nlohmann::json> m_values;
    std::vector<QToolButton *> m_buttons;
};

} // namespace cc::ui
