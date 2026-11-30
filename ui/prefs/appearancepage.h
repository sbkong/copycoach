// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "generated/settingkeys.h"
#include "ui/prefs/preferencesdialog.h"
#include "ui/routine/settingsegment.h"

#include <vector>

class QFormLayout;

// Preferences > appearance (ia.md section 7): theme, font size, fretboard wood. Segments apply immediately.
namespace cc::ui
{

class Settings;
class Theme;

class AppearancePage final : public PreferencesPageBase
{
    Q_OBJECT
public:
    AppearancePage(const Theme &theme, Settings &settings, QWidget *parent = nullptr);

    void restoreDefaults() override;

private:
    void addRow(QFormLayout *form, const QString &title, std::vector<SettingSegment::Choice> choices);

    const Theme *m_theme;
    Settings *m_settings;
    std::vector<setting::Key> m_keys;
};

} // namespace cc::ui
