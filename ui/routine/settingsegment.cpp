// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/settingsegment.h"

#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <QToolButton>

namespace cc::ui
{

SettingSegment::SettingSegment(Settings &settings, const Theme &theme, const Spec &spec, QWidget *parent)
    : SegmentFrame(theme, parent)
    , m_settings(&settings)
    , m_key(spec.key)
{
    for (const Choice &choice : spec.choices) {
        addChoice(choice, spec.subject);
    }
    connect(m_settings, &Settings::valueChanged, this, [this](setting::Key changed) {
        if (changed == m_key) {
            sync();
        }
    });
    sync();
}

void SettingSegment::addChoice(const Choice &choice, const QString &subject)
{
    const QToolButton *button = addButton(choice.label, subject + QLatin1Char(' ') + choice.label);
    connect(button, &QToolButton::clicked, this, [this, value = choice.value] {
        m_settings->setValue(m_key, value);
    });
    m_values.push_back(choice.value);
}

void SettingSegment::sync()
{
    const nlohmann::json current = m_settings->value(m_key);
    for (std::size_t i = 0; i < buttons().size(); ++i) {
        buttons()[i]->setChecked(m_values[i] == current);
    }
}

} // namespace cc::ui
