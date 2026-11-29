// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/settingsegment.h"

#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <QHBoxLayout>
#include <QToolButton>

namespace cc::ui
{

SettingSegment::SettingSegment(Settings &settings, const Theme &theme, const Spec &spec, QWidget *parent)
    : QWidget(parent)
    , m_settings(&settings)
    , m_key(spec.key)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(theme.spacing(theme::Spacing::Unit));
    for (const Choice &choice : spec.choices) {
        addChoice(layout, choice, spec.subject);
    }
    connect(m_settings, &Settings::valueChanged, this, [this](setting::Key changed) {
        if (changed == m_key) {
            sync();
        }
    });
    sync();
}

void SettingSegment::addChoice(QHBoxLayout *into, const Choice &choice, const QString &subject)
{
    auto *button = new QToolButton(this);
    button->setText(choice.label);
    button->setCheckable(true);
    button->setAutoExclusive(true);
    button->setAccessibleName(subject + QLatin1Char(' ') + choice.label);
    connect(button, &QToolButton::clicked, this, [this, value = choice.value] {
        m_settings->setValue(m_key, value);
    });
    into->addWidget(button);
    m_values.push_back(choice.value);
    m_buttons.push_back(button);
}

const std::vector<QToolButton *> &SettingSegment::buttons() const
{
    return m_buttons;
}

void SettingSegment::sync()
{
    const nlohmann::json current = m_settings->value(m_key);
    for (std::size_t i = 0; i < m_buttons.size(); ++i) {
        m_buttons[i]->setChecked(m_values[i] == current);
    }
}

} // namespace cc::ui
