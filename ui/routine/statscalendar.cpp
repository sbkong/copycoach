// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/statscalendar.h"

#include "core/routine/journal.h"
#include "ui/routine/statsmodel.h"
#include "ui/theme/theme.h"

#include <QHelpEvent>
#include <QLocale>
#include <QPainter>
#include <QToolTip>

#include <algorithm>
#include <array>
#include <chrono>

namespace cc::ui
{

namespace
{

using theme::Token;

constexpr int secondsPerMinute = 60;
constexpr int cellHeight = 72;
constexpr int cellGap = 4;
constexpr qreal cellRadius = 4.0;
constexpr qreal cellPenWidth = 1.5;
constexpr qreal todayPenWidth = 2.0;
// Alpha of the marker ink for heat level 1..4 (GitHub's four greens, user 2026-12-06); level 0 is the bare cell.
constexpr std::array<float, CalendarView::levels> heatAlpha{0.2F, 0.4F, 0.6F, 0.85F};

QString journalLines(const routine::PracticeJournal &journal)
{
    QStringList lines;
    const auto add = [&lines](const QString &label, const std::string &text) {
        if (!text.empty()) {
            lines << label + QString::fromStdString(text);
        }
    };
    add(QStringLiteral("메모: "), journal.memo);
    add(QStringLiteral("잘된 것: "), journal.good);
    add(QStringLiteral("아쉬운 것: "), journal.bad);
    add(QStringLiteral("다음에 할 것: "), journal.next);
    return lines.join(QLatin1Char('\n'));
}

stats::LocalDay localDay(QDate date)
{
    return std::chrono::local_days{std::chrono::year_month_day{std::chrono::year{date.year()},
                                                               std::chrono::month{static_cast<unsigned>(date.month())},
                                                               std::chrono::day{static_cast<unsigned>(date.day())}}};
}

} // namespace

CalendarView::CalendarView(const Theme &theme, const StatsModel &model, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_model(&model)
    , m_first(QDate::currentDate().addDays(1 - QDate::currentDate().day()))
{
    setAccessibleName(tr("연습 달력"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(m_model, &StatsModel::changed, this, qOverload<>(&QWidget::update));
}

void CalendarView::setJournalDir(std::filesystem::path userDir)
{
    m_journalDir = std::move(userDir);
}

void CalendarView::setMonth(QDate dayInMonth)
{
    m_first = dayInMonth.addDays(1 - dayInMonth.day());
    update();
}

QDate CalendarView::month() const
{
    return m_first;
}

int CalendarView::minutesOn(QDate day) const
{
    return m_model->secondsOn(localDay(day)) / secondsPerMinute;
}

int CalendarView::practisedDays() const
{
    int count = 0;
    for (int d = 0; d < m_first.daysInMonth(); ++d) {
        count += m_model->secondsOn(localDay(m_first.addDays(d))) > 0 ? 1 : 0;
    }
    return count;
}

int CalendarView::monthMinutes() const
{
    int seconds = 0;
    for (int d = 0; d < m_first.daysInMonth(); ++d) {
        seconds += m_model->secondsOn(localDay(m_first.addDays(d)));
    }
    return seconds / secondsPerMinute;
}

QSize CalendarView::sizeHint() const
{
    return {columns * 100, headerHeight() + (rows * (cellHeight + cellGap))};
}

int CalendarView::headerHeight() const
{
    return QFontMetrics(m_theme->font(theme::TypeStyle::Caption)).height() + (cellGap * 2);
}

QRectF CalendarView::cellRect(int row, int column) const
{
    const qreal cellWidth = static_cast<qreal>(width()) / columns;
    return {(column * cellWidth) + (cellGap / 2.0),
            static_cast<qreal>(headerHeight() + (row * (cellHeight + cellGap))),
            cellWidth - cellGap,
            static_cast<qreal>(cellHeight)};
}

int CalendarView::busiestSeconds() const
{
    int busiest = 0;
    for (int d = 0; d < m_first.daysInMonth(); ++d) {
        busiest = std::max(busiest, m_model->secondsOn(localDay(m_first.addDays(d))));
    }
    return busiest;
}

int CalendarView::levelOn(QDate day) const
{
    const int seconds = m_model->secondsOn(localDay(day));
    const int busiest = busiestSeconds();
    if (seconds <= 0 || busiest <= 0) {
        return 0;
    }
    return std::clamp(((seconds * levels) + busiest - 1) / busiest, 1, levels);
}

QString CalendarView::tooltipFor(QDate day) const
{
    QString text = tr("%1월 %2일 · %3분").arg(day.month()).arg(day.day()).arg(minutesOn(day));
    if (m_journalDir.empty()) {
        return text;
    }
    const auto journal =
        routine::loadJournal(routine::journalPath(m_journalDir, day.toString(Qt::ISODate).toStdString()));
    if (journal && !journal->empty()) {
        text += QLatin1Char('\n') + journalLines(*journal);
    }
    return text;
}

std::optional<QDate> CalendarView::dayAt(QPoint point) const
{
    const int leading = m_first.dayOfWeek() % columns;
    for (int d = 0; d < m_first.daysInMonth(); ++d) {
        const int index = leading + d;
        if (cellRect(index / columns, index % columns).contains(point)) {
            return m_first.addDays(d);
        }
    }
    return std::nullopt;
}

/// Hovering a day shows its minutes and journal (user 2026-12-06 "날짜에 마우스 오버 시 메모, 총평(지금 돌아보기)을
/// 보고 싶음").
bool CalendarView::event(QEvent *event)
{
    if (event->type() == QEvent::ToolTip) {
        const auto *help =
            static_cast<const QHelpEvent *>(event); // NOLINT(cppcoreguidelines-pro-type-static-cast-downcast)
        if (const auto day = dayAt(help->pos())) {
            QToolTip::showText(help->globalPos(), tooltipFor(*day), this);
        } else {
            QToolTip::hideText();
        }
        return true;
    }
    return QWidget::event(event);
}

void CalendarView::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    paintHeader(painter);
    const int leading = m_first.dayOfWeek() % columns; // Qt: Monday 1 .. Sunday 7; our column 0 is Sunday
    for (int d = 0; d < m_first.daysInMonth(); ++d) {
        const int index = leading + d;
        paintCell(painter, m_first.addDays(d), cellRect(index / columns, index % columns));
    }
}

void CalendarView::paintHeader(QPainter &painter) const
{
    painter.setFont(m_theme->font(theme::TypeStyle::Caption));
    painter.setPen(m_theme->color(Token::ContentColorSecondary));
    const QLocale korean(QLocale::Korean);
    for (int column = 0; column < columns; ++column) {
        const int qtDay = column == 0 ? 7 : column; // Sunday first
        const QRectF box(cellRect(0, column).left(), 0, cellRect(0, column).width(), headerHeight());
        painter.drawText(box, Qt::AlignCenter, korean.dayName(qtDay, QLocale::ShortFormat));
    }
}

/// A line-drawn cell filled with marker ink by heat level, the day number top-left, today in a heavier frame.
void CalendarView::paintCell(QPainter &painter, QDate day, const QRectF &box) const
{
    const bool today = day == QDate::currentDate();
    const int level = levelOn(day);
    QColor heat = m_theme->color(Token::MarkerColor);
    heat.setAlphaF(level > 0 ? heatAlpha[static_cast<std::size_t>(level - 1)] : 0.0F);
    painter.setBrush(level > 0 ? QBrush(heat) : Qt::NoBrush);
    painter.setPen(QPen(m_theme->color(today ? Token::ContentColorDefault : Token::BorderColorDefault),
                        today ? todayPenWidth : cellPenWidth));
    painter.drawRoundedRect(box.adjusted(1, 1, -1, -1), cellRadius, cellRadius);
    const QRectF inner = box.adjusted(cellGap * 2, cellGap, -cellGap * 2, -cellGap);
    painter.setPen(m_theme->color(today || level > 0 ? Token::ContentColorDefault : Token::ContentColorSecondary));
    painter.setFont(m_theme->font(theme::TypeStyle::Caption, true));
    painter.drawText(inner, Qt::AlignLeft | Qt::AlignTop, QString::number(day.day()));
}

} // namespace cc::ui
