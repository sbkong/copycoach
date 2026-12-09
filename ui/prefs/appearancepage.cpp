// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/prefs/appearancepage.h"

#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <QColorDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPixmap>
#include <QToolButton>
#include <QVBoxLayout>

#include <nlohmann/json.hpp>

#include <array>
#include <utility>

namespace cc::ui
{

namespace
{

constexpr std::array<setting::Key, 3> rowKeys{setting::Key::AppearanceTheme,
                                              setting::Key::AppearanceFontSize,
                                              setting::Key::AppearanceFretboardWood};

constexpr int degreeCount = 7;
constexpr int swatchPx = 22;

/// The degree's role colour token (the default when the user has set no custom colour): 1·3·5·7 by role, the
/// rest the tension colour — the same mapping the scale uses (slotbuilder scaleDegreeColor).
theme::Token degreeRoleToken(int degree)
{
    switch (degree) {
    case 1:
        return theme::Token::DegreeRootColor;
    case 3:
        return theme::Token::DegreeThirdColor;
    case 5:
        return theme::Token::DegreeFifthColor;
    case 7:
        return theme::Token::DegreeSeventhColor;
    default:
        return theme::Token::DegreeTensionColor;
    }
}

/// The user's colour for a degree from view.degree-colors, or an invalid QColor when none is set.
QColor customDegreeColor(const nlohmann::json &colors, int degree)
{
    if (!colors.is_array() || degree < 1 || std::cmp_less(colors.size(), degree)) {
        return {};
    }
    const nlohmann::json &entry = colors[static_cast<std::size_t>(degree - 1)];
    return entry.is_string() ? QColor(QString::fromStdString(entry.get<std::string>())) : QColor{};
}

} // namespace

AppearancePage::AppearancePage(const Theme &theme, Settings &settings, QWidget *parent)
    : PreferencesPageBase(parent)
    , m_theme(&theme)
    , m_settings(&settings)
{
    auto *layout = new QVBoxLayout(this);
    auto *heading = new QLabel(tr("화면"), this);
    heading->setFont(theme.font(theme::TypeStyle::Subtitle));
    layout->addWidget(heading);
    auto *form = new QFormLayout();
    addRow(form, tr("테마"), {{"dark", tr("다크")}, {"light", tr("라이트")}, {"system", tr("시스템")}});
    addRow(form, tr("글꼴 크기"), {{"normal", tr("보통")}, {"large", tr("크게")}});
    // the routine fretboard's wood (user 2026-11-30); the dots recolour with it
    addRow(form, tr("지판"), {{"ebony", tr("흑단")}, {"rosewood", tr("로즈우드")}, {"maple", tr("메이플")}});
    layout->addLayout(form);
    buildDegreeColors(layout);
    layout->addWidget(new QLabel(tr("글꼴 크기는 재실행 시 적용됩니다."), this));
    layout->addStretch();
}

/// 스케일 도수 색: one swatch per degree 1..7 (user 2026-12-09). A click opens the colour picker; an unset degree
/// keeps its role colour (the default on the board).
void AppearancePage::buildDegreeColors(QBoxLayout *into)
{
    into->addWidget(new QLabel(tr("스케일 도수 색"), this));
    auto *row = new QHBoxLayout();
    row->setContentsMargins(0, 0, 0, 0);
    for (int degree = 1; degree <= degreeCount; ++degree) {
        auto *button = new QToolButton(this);
        button->setText(QString::number(degree));
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setIconSize(QSize(swatchPx, swatchPx));
        button->setAccessibleName(tr("도수 %1 색").arg(degree));
        connect(button, &QToolButton::clicked, this, [this, degree] {
            pickDegreeColor(degree);
        });
        m_degreeSwatches[static_cast<std::size_t>(degree - 1)] = button;
        row->addWidget(button);
        updateSwatch(degree);
    }
    row->addStretch();
    into->addLayout(row);
}

QColor AppearancePage::effectiveDegreeColor(int degree) const
{
    const QColor custom = customDegreeColor(m_settings->value(setting::Key::ViewDegreeColors), degree);
    return custom.isValid() ? custom : m_theme->color(degreeRoleToken(degree));
}

void AppearancePage::updateSwatch(int degree)
{
    QPixmap pixmap(swatchPx, swatchPx);
    pixmap.fill(effectiveDegreeColor(degree));
    m_degreeSwatches[static_cast<std::size_t>(degree - 1)]->setIcon(QIcon(pixmap));
}

void AppearancePage::pickDegreeColor(int degree)
{
    const QColor picked = QColorDialog::getColor(effectiveDegreeColor(degree), this, tr("도수 %1 색").arg(degree));
    if (!picked.isValid()) {
        return;
    }
    nlohmann::json colors = m_settings->value(setting::Key::ViewDegreeColors);
    if (!colors.is_array()) {
        colors = nlohmann::json::array();
    }
    while (std::cmp_less(colors.size(), degreeCount)) {
        colors.push_back("");
    }
    colors[static_cast<std::size_t>(degree - 1)] = picked.name().toStdString();
    m_settings->setValue(setting::Key::ViewDegreeColors, colors);
    updateSwatch(degree);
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
    m_settings->setValue(setting::Key::ViewDegreeColors, Settings::defaultValue(setting::Key::ViewDegreeColors));
    for (int degree = 1; degree <= degreeCount; ++degree) {
        updateSwatch(degree);
    }
}

} // namespace cc::ui
