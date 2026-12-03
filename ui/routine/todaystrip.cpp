// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/todaystrip.h"

#include "ui/routine/routinesession.h"
#include "ui/routine/routinetimer.h"
#include "ui/theme/theme.h"

#include <QAction>
#include <QDate>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QToolButton>

#include <algorithm>
#include <string>
#include <vector>

namespace cc::ui
{

namespace
{

QString keyName(theory::PitchClass key)
{
    const std::string_view view = theory::flatName(key);
    return QString::fromUtf8(view.data(), static_cast<qsizetype>(view.size()));
}

} // namespace

TodayStrip::TodayStrip(const Theme &theme,
                       RoutineSession &session,
                       RoutineTimerController &timer,
                       TimerActions actions,
                       QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_session(&session)
    , m_timer(&timer)
    , m_today(new QLabel(this))
    , m_reassign(new QToolButton(this))
    , m_timerButton(new QToolButton(this))
    , m_resetButton(new QToolButton(this))
{
    auto *layout = new QHBoxLayout(this);
    const int control = theme.spacing(theme::Spacing::Control);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    layout->setContentsMargins(edge, control, edge, control); // its own gutter: the rule under it runs full width
    layout->setSpacing(theme.spacing(theme::Spacing::Control));
    addToday(layout);
    layout->addStretch();
    addTimer(layout, actions);
    connect(m_reassign, &QToolButton::clicked, this, &TodayStrip::reassignRequested);
    connect(m_session, &RoutineSession::slotsChanged, this, &TodayStrip::sync);
    connect(m_timer, &RoutineTimerController::changed, this, &TodayStrip::syncTimer);
    sync();
    syncTimer();
}

/// "오늘" caption, the plan text, and the plan-back button.
void TodayStrip::addToday(QHBoxLayout *into)
{
    auto *caption = new QLabel(tr("오늘"), this);
    caption->setFont(m_theme->font(theme::TypeStyle::Body));
    QPalette palette = caption->palette();
    palette.setColor(QPalette::WindowText, m_theme->color(theme::Token::ContentColorSecondary));
    caption->setPalette(palette);
    into->addWidget(caption);
    m_today->setFont(m_theme->font(theme::TypeStyle::BodyStrong));
    m_today->setAccessibleName(tr("오늘 루틴"));
    into->addWidget(m_today);
    m_reassign->setText(tr("오늘 루틴대로"));
    m_reassign->setToolTip(tr("키와 선법을 오늘 루틴대로 되돌립니다"));
    m_reassign->setAccessibleName(tr("오늘 루틴대로 되돌리기"));
    into->addWidget(m_reassign);
}

/// "일시정지 · 06:40" while running, "시작 · 10:00" otherwise, and the reset next to it. The buttons trigger the
/// registry actions, so the menu and the shortcuts stay the single source.
void TodayStrip::addTimer(QHBoxLayout *into, TimerActions actions)
{
    m_timerButton->setFont(m_theme->font(theme::TypeStyle::BodyStrong, true));
    m_timerButton->setAccessibleName(tr("타이머 시작/일시정지"));
    connect(m_timerButton, &QToolButton::clicked, actions.toggle, &QAction::trigger);
    into->addWidget(m_timerButton);
    m_resetButton->setText(tr("재설정"));
    m_resetButton->setToolTip(tr("타이머를 처음으로 되돌립니다"));
    m_resetButton->setAccessibleName(tr("타이머 재설정"));
    m_resetButton->setAutoRaise(true);
    connect(m_resetButton, &QToolButton::clicked, actions.reset, &QAction::trigger);
    into->addWidget(m_resetButton);
}

/// "토요일 · 복습 · 키 C · F" or "월요일 · 선법 2 · 키 C · F"; the plan-back button only while the session differs.
void TodayStrip::sync()
{
    const theory::WeekdayPlan &plan = m_session->todayPlan();
    const QString day = QLocale(QLocale::Korean).dayName(QDate::currentDate().dayOfWeek(), QLocale::LongFormat);
    const QString keys = keyName(plan.keys[0]) + QStringLiteral(" · ") + keyName(plan.keys[1]);
    m_today->setText(plan.review ? tr("%1 · 복습 · 키 %2").arg(day, keys)
                                 : tr("%1 · 선법 %2 · 키 %3").arg(day).arg(plan.mode).arg(keys));
    m_reassign->setVisible(!followsPlan(plan));
}

/// Paused and finished show the secondary text colour (components.md section 2.1).
void TodayStrip::syncTimer()
{
    const routine::TimerState state = m_timer->timer().state();
    const bool running = state == routine::TimerState::Running;
    m_timerButton->setText((running ? tr("일시정지") : tr("시작")) + QStringLiteral(" · ") + m_timer->remainingText());
    m_timerButton->setToolTip(running ? tr("타이머 일시정지") : tr("타이머 시작"));
    const bool dimmed = state == routine::TimerState::Paused || state == routine::TimerState::Finished;
    QPalette palette = m_timerButton->palette();
    palette.setColor(QPalette::ButtonText,
                     m_theme->color(dimmed ? theme::Token::ContentColorSecondary : theme::Token::ContentColorDefault));
    m_timerButton->setPalette(palette);
}

/// The same two keys (any order) and, on a non-review day in module 01, the plan's mode.
bool TodayStrip::followsPlan(const theory::WeekdayPlan &plan) const
{
    std::vector<theory::PitchClass> keys = m_session->state().keys;
    std::ranges::sort(keys);
    std::vector<theory::PitchClass> planned{plan.keys[0], plan.keys[1]};
    std::ranges::sort(planned);
    if (keys != planned) {
        return false;
    }
    const routine::ModuleDefinition *module = m_session->module();
    if (plan.review || module == nullptr || module->id != "01") {
        return true;
    }
    const auto it = m_session->state().options.find("mode");
    return it != m_session->state().options.end() && it->second == std::to_string(plan.mode);
}

} // namespace cc::ui
