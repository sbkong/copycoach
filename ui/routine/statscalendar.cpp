// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/statscalendar.h"

#include "ui/routine/statsmodel.h"
#include "ui/theme/theme.h"

#include <QLocale>
#include <QPainter>

#include <algorithm>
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
constexpr int chartHeight = 150;
constexpr int axisHeight = 20; // the day labels under the bars
constexpr int barGap = 6;

/// Alpha of the accent tint for step 1..4; step 0 is the plain cell.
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

/// ceil(4 x minutes / the month's busiest day) as the heatmap does; 0 for an empty day.
QString CalendarView::markOn(QDate day) const
{
    const int seconds = m_model->secondsOn(localDay(day));
    if (seconds >= m_model->minDaySeconds()) {
        return QStringLiteral("✓");
    }
    return seconds > 0 ? QStringLiteral("◐") : QString();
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

/// A line-drawn cell: the day number top-left, the marker ✓ / ◐ bottom-right, today in a heavier frame.
void CalendarView::paintCell(QPainter &painter, QDate day, const QRectF &box) const
{
    const bool today = day == QDate::currentDate();
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(m_theme->color(today ? Token::ContentColorDefault : Token::BorderColorDefault),
                        today ? todayPenWidth : cellPenWidth));
    painter.drawRoundedRect(box.adjusted(1, 1, -1, -1), cellRadius, cellRadius);
    const QRectF inner = box.adjusted(cellGap * 2, cellGap, -cellGap * 2, -cellGap);
    painter.setPen(m_theme->color(today ? Token::ContentColorDefault : Token::ContentColorSecondary));
    painter.setFont(m_theme->font(theme::TypeStyle::Caption, true));
    painter.drawText(inner, Qt::AlignLeft | Qt::AlignTop, QString::number(day.day()));
    const QString mark = markOn(day);
    if (!mark.isEmpty()) {
        painter.setPen(m_theme->color(Token::MarkerColor));
        painter.setFont(m_theme->font(theme::TypeStyle::BodyLargeStrong));
        painter.drawText(inner, Qt::AlignRight | Qt::AlignBottom, mark);
    }
}

DaysChartView::DaysChartView(const Theme &theme, const StatsModel &model, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_model(&model)
{
    setAccessibleName(tr("최근 14일 연습 시간"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(m_model, &StatsModel::changed, this, qOverload<>(&QWidget::update));
}

int DaysChartView::scaleMinutes() const
{
    int busiest = 0;
    const QDate today = QDate::currentDate();
    for (int d = 0; d < days; ++d) {
        busiest = std::max(busiest, m_model->secondsOn(localDay(today.addDays(d + 1 - days))));
    }
    return std::max(1, (busiest + secondsPerMinute - 1) / secondsPerMinute);
}

QSize DaysChartView::sizeHint() const
{
    return {days * 40, chartHeight};
}

/// Bars from the oldest day on the left to today on the right; the scale label top-left, the day numbers
/// under the baseline with today in bold.
void DaysChartView::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QFont caption = m_theme->font(theme::TypeStyle::Caption, true);
    const int labelHeight = QFontMetrics(caption).height();
    const qreal top = labelHeight + barGap;
    const qreal baseline = height() - axisHeight;
    const qreal slot = static_cast<qreal>(width()) / days;
    const int scale = scaleMinutes();
    const QDate today = QDate::currentDate();
    for (int d = 0; d < days; ++d) {
        const QDate day = today.addDays(d + 1 - days);
        const qreal minutes = m_model->secondsOn(localDay(day)) / static_cast<qreal>(secondsPerMinute);
        const qreal barHeight = (baseline - top) * minutes / scale;
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_theme->color(day == today ? Token::AccentColorDefault : Token::MarkerColor));
        painter.drawRect(QRectF((d * slot) + (barGap / 2.0), baseline - barHeight, slot - barGap, barHeight));
        QFont dayFont = caption;
        dayFont.setBold(day == today);
        painter.setFont(dayFont);
        painter.setPen(m_theme->color(day == today ? Token::ContentColorDefault : Token::ContentColorSecondary));
        painter.drawText(QRectF(d * slot, baseline, slot, axisHeight), Qt::AlignCenter, QString::number(day.day()));
    }
    painter.setPen(QPen(m_theme->color(Token::BorderColorEmphasis), todayPenWidth));
    painter.drawLine(QPointF(0, baseline), QPointF(width(), baseline));
    painter.setFont(caption);
    painter.setPen(m_theme->color(Token::ContentColorSecondary));
    painter.drawText(QRectF(barGap, 2, width(), labelHeight), Qt::AlignLeft | Qt::AlignVCenter, tr("%1분").arg(scale));
}

} // namespace cc::ui
