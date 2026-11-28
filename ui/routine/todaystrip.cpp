// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/todaystrip.h"

#include "ui/routine/routinesession.h"
#include "ui/theme/theme.h"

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

/// Today's plan and the Qt weekday it came from.
std::pair<const theory::WeekdayPlan *, int> todaysPlan(const RoutineSession &session)
{
    const int qtDay = QDate::currentDate().dayOfWeek(); // 1 = Monday .. 7 = Sunday
    const auto weekday = static_cast<theory::Weekday>(qtDay % 7);
    return {&session.definition().weekdayPlan[static_cast<std::size_t>(weekday)], qtDay};
}

} // namespace

TodayStrip::TodayStrip(const Theme &theme, RoutineSession &session, QWidget *parent)
    : QWidget(parent)
    , m_session(&session)
    , m_today(new QLabel(this))
    , m_reassign(new QToolButton(this))
{
    auto *layout = new QHBoxLayout(this);
    const int edge = theme.spacing(theme::Spacing::ContentArea);
    const int unit = theme.spacing(theme::Spacing::Unit);
    layout->setContentsMargins(edge, unit, edge, unit);
    layout->setSpacing(theme.spacing(theme::Spacing::Control));
    auto *caption = new QLabel(tr("오늘 루틴"), this);
    caption->setFont(theme.font(theme::TypeStyle::Caption));
    QPalette palette = caption->palette();
    palette.setColor(QPalette::WindowText, theme.color(theme::Token::ContentColorSecondary));
    caption->setPalette(palette);
    layout->addWidget(caption);
    m_today->setAccessibleName(tr("오늘 루틴"));
    layout->addWidget(m_today);
    m_reassign->setText(tr("오늘 루틴대로"));
    m_reassign->setToolTip(tr("키와 선법을 오늘 루틴대로 되돌립니다"));
    m_reassign->setAccessibleName(tr("오늘 루틴대로 되돌리기"));
    layout->addWidget(m_reassign);
    layout->addStretch();
    connect(m_reassign, &QToolButton::clicked, this, &TodayStrip::reassignRequested);
    connect(m_session, &RoutineSession::slotsChanged, this, &TodayStrip::sync);
    sync();
}

/// "토요일 · 복습 · 키 C · F" or "월요일 · 선법 2 · 키 C · F"; the button only while the session differs.
void TodayStrip::sync()
{
    const auto [plan, qtDay] = todaysPlan(*m_session);
    const QString day = QLocale(QLocale::Korean).dayName(qtDay, QLocale::LongFormat);
    const QString keys = keyName(plan->keys[0]) + QStringLiteral(" · ") + keyName(plan->keys[1]);
    m_today->setText(plan->review ? tr("%1 · 복습 · 키 %2").arg(day, keys)
                                  : tr("%1 · 선법 %2 · 키 %3").arg(day).arg(plan->mode).arg(keys));
    m_reassign->setVisible(!followsPlan(*plan));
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
