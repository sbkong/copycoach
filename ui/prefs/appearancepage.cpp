// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/prefs/appearancepage.h"

#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include <array>
#include <utility>

namespace cc::ui
{

namespace
{

constexpr std::array<setting::Key, 3> rowKeys{setting::Key::AppearanceTheme,
                                              setting::Key::AppearanceFontSize,
                                              setting::Key::AppearanceFretboardWood};

} // namespace

AppearancePage::AppearancePage(const Theme &theme, Settings &settings, QWidget *parent)
    : PreferencesPageBase(parent)
    , m_theme(&theme)
    , m_settings(&settings)
{
    auto *layout = new QVBoxLayout(this);
    auto *heading = new QLabel(tr("외관"), this);
    heading->setFont(theme.font(theme::TypeStyle::Subtitle));
    layout->addWidget(heading);
    auto *form = new QFormLayout();
    addRow(form, tr("테마"), {{"dark", tr("다크")}, {"light", tr("라이트")}, {"system", tr("시스템 따름")}});
    addRow(form, tr("글꼴 크기"), {{"normal", tr("보통")}, {"large", tr("크게")}});
    // the routine fretboard's wood (user 2026-11-30); the dots recolour with it
    addRow(form, tr("지판"), {{"ebony", tr("흑단")}, {"rosewood", tr("로즈우드")}, {"maple", tr("메이플")}});
    layout->addLayout(form);
    layout->addWidget(new QLabel(tr("글꼴 크기는 다음 실행부터 전체에 적용됩니다 (커스텀 뷰는 즉시)."), this));
    layout->addStretch();
}

/// One setting = one segment; the title doubles as the accessible-name prefix ("테마 라이트").
void AppearancePage::addRow(QFormLayout *form, const QString &title, std::vector<SettingSegment::Choice> choices)
{
    const setting::Key key = rowKeys[m_keys.size()];
    auto *row = new QWidget(this);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(new SettingSegment(*m_settings, *m_theme, {key, title, std::move(choices)}, row));
    layout->addStretch();
    form->addRow(title, row);
    m_keys.push_back(key);
}

void AppearancePage::restoreDefaults()
{
    for (const setting::Key key : m_keys) {
        m_settings->setValue(key, Settings::defaultValue(key));
    }
}

} // namespace cc::ui
