// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/modulehead.h"

#include "core/routine/definition.h"
#include "core/routine/rhythmtext.h"
#include "core/routine/timer.h"
#include "core/theory/pitch.h"
#include "core/theory/rudiment.h"
#include "ui/routine/optionnames.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/routinetimer.h"
#include "ui/theme/ink.h"
#include "ui/theme/theme.h"

#include <QAction>
#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>

#include <algorithm>
#include <map>
#include <string>

namespace cc::ui
{

namespace
{

constexpr int secondsPerMinute = 60;

QLabel *inkLabel(const Theme &theme, theme::TypeStyle style, theme::Token ink, bool tabular, QWidget *parent)
{
    auto *label = new QLabel(parent);
    label->setFont(theme.font(style, tabular));
    bindInk(label, QPalette::WindowText, ink, theme);
    return label;
}

QString crossingWord(theory::StringCrossing crossing)
{
    if (crossing == theory::StringCrossing::Outside) {
        return ModuleHead::tr("아웃사이드");
    }
    return crossing == theory::StringCrossing::Inside ? ModuleHead::tr("인사이드") : ModuleHead::tr("번갈아");
}

/// What a rudiment practises, per mode (rudiment.md sections 3 and 15): "5·4번 줄 · 아웃사이드", "세 줄 롤 · 포워드",
/// "페달 · 5·4번 줄 · 아웃사이드". The crossing comes from the slot's pattern.
QString rudimentLine(const RoutineSession &session)
{
    const auto &options = session.state().options;
    const auto value = [&options](const char *name, const char *fallback) {
        const auto it = options.find(name);
        return it == options.end() ? std::string(fallback) : it->second;
    };
    if (session.state().modeId == "three-string") {
        return ModuleHead::tr("세 줄 롤 · %1").arg(optionLabel("roll", value("roll", "forward")));
    }
    const QString crossing = session.slotList().empty() ? QString() : crossingWord(session.slotList().front().crossing);
    if (session.state().modeId == "multi-string") { // "6~1번 줄 · 건너뛰기 · 인사이드"
        const QString span = ModuleHead::tr("%1번 줄").arg(optionLabel("span", value("span", "64")));
        const QString order = value("skip", "off") == "on" ? ModuleHead::tr(" · 건너뛰기") : QString();
        return ModuleHead::tr("%1%2 · %3").arg(span, order, crossing);
    }
    const QString strings = ModuleHead::tr("%1번 줄 · %2").arg(optionLabel("pair", value("pair", "54")), crossing);
    return session.state().modeId == "pedal-tone" ? ModuleHead::tr("페달 · %1").arg(strings) : strings;
}

/// "8분음표 · 31~40 · 스케일": the page's topic, its numbers and the mode's name; a pattern the user registered
/// is "8분음표 31번 · 스케일". Nothing registered: a word that says so.
QString rhythmLine(const RoutineSession &session)
{
    const routine::Lick *pattern = session.phrase(routine::PhraseKind::Rhythm);
    if (pattern == nullptr) {
        return ModuleHead::tr("등록한 리듬 없음");
    }
    const QString mode = session.mode() != nullptr ? QString::fromStdString(session.mode()->name) : QString();
    if (session.showingPicked()) { // "고른 패턴 5개 · 스케일"
        return ModuleHead::tr("고른 패턴 %1개 · %2").arg(session.pickedPatterns().size()).arg(mode);
    }
    if (routine::isBuiltInRhythm(*pattern)) {
        return ModuleHead::tr("%1 · %2 · %3")
            .arg(QString::fromStdString(pattern->name), QString::fromStdString(pattern->source), mode);
    }
    const QString topic = QString::fromStdString(pattern->genre);
    const QString number = ModuleHead::tr("%1번").arg(QString::fromStdString(pattern->name));
    return ModuleHead::tr("%1 · %2").arg(topic.isEmpty() ? number : topic + QLatin1Char(' ') + number, mode);
}

/// "Blues turnaround (원래 G)": the lick, with the key it was written in when it is being played in another one.
/// Nothing registered yet: a word that says so.
QString lickLine(const RoutineSession &session)
{
    const routine::Lick *lick = session.lick();
    if (lick == nullptr) {
        return ModuleHead::tr("등록한 릭 없음");
    }
    const QString name = QString::fromStdString(lick->name);
    const bool moved = lick->key.tonic != session.state().currentKey;
    return moved ? ModuleHead::tr("%1 (원래 %2)").arg(name, keyLabel(lick->key.tonic)) : name;
}

} // namespace

ModuleHead::ModuleHead(const Theme &theme,
                       RoutineSession &session,
                       RoutineTimerController &timer,
                       TimerActions actions,
                       QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_session(&session)
    , m_timer(&timer)
    , m_module(inkLabel(theme, theme::TypeStyle::Subtitle, theme::Token::ContentColorDefault, false, this))
    , m_time(new QToolButton(this))
    , m_reset(new QToolButton(this))
{
    auto *layout = new QHBoxLayout(this);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    const int control = theme.spacing(theme::Spacing::Control);
    layout->setContentsMargins(edge, control, edge, control); // its own gutter: the rule under it runs full width
    layout->setSpacing(control);
    m_module->setAccessibleName(tr("현재 모듈"));
    buildTimer(theme, actions);
    layout->addWidget(m_module);
    layout->addStretch();
    layout->addWidget(m_time);
    layout->addWidget(m_reset);
    connect(m_session, &RoutineSession::slotsChanged, this, &ModuleHead::sync);
    connect(m_timer, &RoutineTimerController::changed, this, &ModuleHead::sync);
    sync();
}

/// The time is a flat toggle (start / pause), 재설정 beside it; both trigger the registry actions (2026-12-07).
void ModuleHead::buildTimer(const Theme &theme, TimerActions actions)
{
    m_time->setFont(theme.font(theme::TypeStyle::Body, true)); // tabular, as the label was, but now a flat toggle
    m_time->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_time->setAutoRaise(true);
    m_time->setAccessibleName(tr("연습 시작/멈춤"));
    if (actions.toggle != nullptr) {
        connect(m_time, &QToolButton::clicked, actions.toggle, &QAction::trigger);
    }
    m_reset->setText(tr("재설정"));
    m_reset->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_reset->setAutoRaise(true);
    m_reset->setToolTip(tr("연습 시간을 처음으로 되돌립니다"));
    m_reset->setAccessibleName(tr("연습 재설정"));
    if (actions.reset != nullptr) {
        connect(m_reset, &QToolButton::clicked, actions.reset, &QAction::trigger);
    }
}

QString ModuleHead::moduleText() const
{
    return m_module->text();
}

QString ModuleHead::timeText() const
{
    return m_time->text();
}

/// "쉘 + 드롭 2" · "03:20 / 10:00" (the elapsed time of this module against its length, one clock format).
void ModuleHead::sync()
{
    const auto &modules = m_session->definition().modules;
    const int index = RoutineTimerController::moduleIndexOf(m_session->state().moduleId);
    const auto at = static_cast<std::size_t>(index);
    if (at >= modules.size()) {
        m_module->clear();
        m_time->setText(QString());
        return;
    }
    const routine::ModeDefinition *mode = m_session->mode();
    QString what;
    if (modules[at].id == "01") { // its one mode is the diagonal form: the scale mode is what differs
        const auto scaleMode = m_session->state().options.find("mode");
        what = scaleMode == m_session->state().options.end() ? QString() : optionLabel("mode", scaleMode->second);
    } else if (modules[at].id == "06") { // the lick's name, and its own key when it is played in another
        what = lickLine(*m_session);
    } else if (modules[at].id == "07") { // the pattern's topic and number, then how it is voiced
        what = rhythmLine(*m_session);
    } else if (modules[at].id == "05") { // its one mode says nothing: the pair and the crossing do
        what = rudimentLine(*m_session);
    } else if (mode != nullptr) {
        what = QString::fromStdString(mode->name);
    }
    m_module->setText(
        QStringLiteral("%1 · %2 %3")
            .arg(QString::fromStdString(modules[at].name), keyLabel(m_session->state().currentKey), what));
    const int elapsed = m_timer->timer().elapsedSeconds(index);
    m_time->setText(tr("%1:%2 / %3:00") // the length in the clock format too (user review table 2026-12-07)
                        .arg(elapsed / secondsPerMinute, 2, 10, QLatin1Char('0'))
                        .arg(elapsed % secondsPerMinute, 2, 10, QLatin1Char('0'))
                        .arg(m_timer->lengthSeconds(index) / secondsPerMinute, 2, 10, QLatin1Char('0')));
    const routine::TimerState running = m_timer->timer().state();
    m_time->setToolTip(running == routine::TimerState::Running ? tr("연습 멈춤") : tr("연습 시작"));
    const bool dimmed = running == routine::TimerState::Paused || running == routine::TimerState::Finished;
    bindInk(m_time,
            QPalette::ButtonText,
            dimmed ? theme::Token::ContentColorSecondary : theme::Token::ContentColorDefault,
            *m_theme);
}

} // namespace cc::ui
