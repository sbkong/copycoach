// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "generated/settingkeys.h"
#include "ui/prefs/preferencesdialog.h"
#include "ui/routine/settingsegment.h"

#include <array>
#include <vector>

class QBoxLayout;
class QFormLayout;
class QToolButton;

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
    void buildDegreeColors(QBoxLayout *into); // 7 swatches for view.degree-colors
    void pickDegreeColor(int degree);
    void updateSwatch(int degree);
    [[nodiscard]] QColor effectiveDegreeColor(int degree) const; // the override, or the degree role token

    const Theme *m_theme;
    Settings *m_settings;
    std::vector<setting::Key> m_keys;
    std::array<QToolButton *, 7> m_degreeSwatches{};
};

} // namespace cc::ui
