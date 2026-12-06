// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/modulehead.h"

#include "core/routine/definition.h"
#include "core/theory/pitch.h"
#include "ui/routine/optionnames.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/routinetimer.h"
#include "ui/theme/theme.h"

#include <QHBoxLayout>
#include <QLabel>

namespace cc::ui
{

namespace
{

constexpr int secondsPerMinute = 60;

QLabel *inkLabel(const Theme &theme, theme::TypeStyle style, theme::Token ink, bool tabular, QWidget *parent)
{
    auto *label = new QLabel(parent);
    label->setFont(theme.font(style, tabular));
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, theme.color(ink));
    label->setPalette(palette);
    return label;
}

} // namespace

ModuleHead::ModuleHead(const Theme &theme, RoutineSession &session, RoutineTimerController &timer, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_session(&session)
    , m_timer(&timer)
    , m_module(inkLabel(theme, theme::TypeStyle::Subtitle, theme::Token::ContentColorDefault, false, this))
    , m_time(inkLabel(theme, theme::TypeStyle::Body, theme::Token::ContentColorSecondary, true, this))
{
    auto *layout = new QHBoxLayout(this);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    const int control = theme.spacing(theme::Spacing::Control);
    layout->setContentsMargins(edge, control, edge, control); // its own gutter: the rule under it runs full width
    layout->setSpacing(control);
    m_module->setAccessibleName(tr("현재 모듈"));
    m_time->setAccessibleName(tr("모듈 진행 시간"));
    layout->addWidget(m_module);
    layout->addStretch();
    layout->addWidget(m_time);
    connect(m_session, &RoutineSession::slotsChanged, this, &ModuleHead::sync);
    connect(m_timer, &RoutineTimerController::changed, this, &ModuleHead::sync);
    sync();
}

QString ModuleHead::moduleText() const
{
    return m_module->text();
}

QString ModuleHead::timeText() const
{
    return m_time->text();
}

/// "쉘 + 드랍 2" · "03:20 / 10분" (the elapsed minutes of this module, whatever its state).
void ModuleHead::sync()
{
    const auto &modules = m_session->definition().modules;
    const int index = RoutineTimerController::moduleIndexOf(m_session->state().moduleId);
    const auto at = static_cast<std::size_t>(index);
    if (at >= modules.size()) {
        m_module->clear();
        m_time->clear();
        return;
    }
    const routine::ModeDefinition *mode = m_session->mode();
    QString what;
    if (modules[at].id == "01") { // its one mode is the diagonal form: the scale mode is what differs
        const auto scaleMode = m_session->state().options.find("mode");
        what = scaleMode == m_session->state().options.end() ? QString() : optionLabel("mode", scaleMode->second);
    } else if (mode != nullptr) {
        what = QString::fromStdString(mode->name);
    }
    const std::string_view key = theory::flatName(m_session->state().currentKey);
    m_module->setText(QStringLiteral("%1 · %2 %3")
                          .arg(QString::fromStdString(modules[at].name),
                               QString::fromUtf8(key.data(), static_cast<qsizetype>(key.size())),
                               what));
    const int elapsed = m_timer->timer().elapsedSeconds(index);
    m_time->setText(tr("%1:%2 / %3분")
                        .arg(elapsed / secondsPerMinute, 2, 10, QLatin1Char('0'))
                        .arg(elapsed % secondsPerMinute, 2, 10, QLatin1Char('0'))
                        .arg(m_timer->lengthSeconds(index) / secondsPerMinute));
}

} // namespace cc::ui
