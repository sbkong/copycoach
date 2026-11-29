// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/modulebar.h"

#include "core/routine/definition.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/routinetimer.h"
#include "ui/theme/theme.h"

#include <QToolButton>

namespace cc::ui
{

ModuleBar::ModuleBar(const Theme &theme, RoutineSession &session, RoutineTimerController &timer, QWidget *parent)
    : SegmentFrame(theme, parent)
    , m_session(&session)
    , m_timer(&timer)
{
    setAccessibleName(tr("루틴 모듈"));
    for (const routine::ModuleDefinition &module : m_session->definition().modules) {
        QToolButton *button = addButton(QString(), QString::fromStdString(module.name));
        button->setEnabled(!module.modes.empty()); // 04 waits for its fingerings
        connect(button, &QToolButton::clicked, this, [this, id = module.id] {
            m_session->setModule(id);
        });
    }
    connect(m_timer, &RoutineTimerController::changed, this, &ModuleBar::refreshText);
    connect(m_session, &RoutineSession::slotsChanged, this, &ModuleBar::syncChecked);
    refreshText();
    syncChecked();
}

/// "쉘 + 드랍 2 · 03:20", "✔" once the segment is done (the length is the tooltip); the module on hold says
/// "운지 미정" instead.
QString ModuleBar::textFor(int index) const
{
    const routine::ModuleDefinition &module = m_session->definition().modules[static_cast<std::size_t>(index)];
    QString text = QString::fromStdString(module.name);
    if (module.modes.empty()) {
        return text + tr(" · 운지 미정");
    }
    const int elapsed = m_timer->timer().elapsedSeconds(index);
    const int length = m_timer->lengthSeconds(index);
    text += QStringLiteral(" · %1:%2")
                .arg(elapsed / 60, 2, 10, QLatin1Char('0'))
                .arg(elapsed % 60, 2, 10, QLatin1Char('0'));
    if (length > 0 && elapsed >= length) {
        text += QStringLiteral(" ✔");
    }
    return text;
}

void ModuleBar::refreshText()
{
    for (std::size_t i = 0; i < buttons().size(); ++i) {
        const int index = static_cast<int>(i);
        buttons()[i]->setText(textFor(index));
        const bool held = m_session->definition().modules[i].modes.empty();
        buttons()[i]->setToolTip(held ? QString() : tr("%1분").arg(m_timer->lengthSeconds(index) / 60));
    }
}

/// The checked button follows the session (menu, shortcut, timer) without echoing back into it.
void ModuleBar::syncChecked()
{
    const auto &modules = m_session->definition().modules;
    for (std::size_t i = 0; i < buttons().size() && i < modules.size(); ++i) {
        buttons()[i]->setChecked(modules[i].id == m_session->state().moduleId);
    }
}

} // namespace cc::ui
