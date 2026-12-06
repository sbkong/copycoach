// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QDate>
#include <QWidget>

// The two painters of the full stats view (stats.md section 3 "기록 전체 보기", user 2026-11-29; chalkboard
// look 2026-12-06, routine-chalk-3.html): a month calendar of line-drawn cells with a marker ✓ (a day that
// counts) or ◐ (some practice), and a bar chart of the last 14 days in marker ink, today in accent. Both read
// colours only through Theme and the numbers only through StatsModel.
namespace cc::ui
{

class StatsModel;
class Theme;

class CalendarView final : public QWidget
{
    Q_OBJECT
public:
    static constexpr int columns = 7; // Sunday first
    static constexpr int rows = 6; // enough for any month

    CalendarView(const Theme &theme, const StatsModel &model, QWidget *parent = nullptr);

    /// The month shown; any day of it will do.
    void setMonth(QDate dayInMonth);
    [[nodiscard]] QDate month() const;
    [[nodiscard]] int minutesOn(QDate day) const;
    /// "✓" when the day counts (stats.min-day-minutes), "◐" with less, empty with nothing.
    [[nodiscard]] QString markOn(QDate day) const;
    /// Days of the shown month with any practice, and their minutes together (the header's "N일 연습 · N분").
    [[nodiscard]] int practisedDays() const;
    [[nodiscard]] int monthMinutes() const;
    [[nodiscard]] QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    [[nodiscard]] int headerHeight() const;
    [[nodiscard]] QRectF cellRect(int row, int column) const;
    void paintHeader(QPainter &painter) const;
    void paintCell(QPainter &painter, QDate day, const QRectF &box) const;

    const Theme *m_theme;
    const StatsModel *m_model;
    QDate m_first; // first day of the shown month
};

class DaysChartView final : public QWidget
{
    Q_OBJECT
public:
    static constexpr int days = 14; // today included

    DaysChartView(const Theme &theme, const StatsModel &model, QWidget *parent = nullptr);

    /// Top of the scale in minutes: the busiest day, at least one.
    [[nodiscard]] int scaleMinutes() const;
    [[nodiscard]] QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    const Theme *m_theme;
    const StatsModel *m_model;
};

} // namespace cc::ui
