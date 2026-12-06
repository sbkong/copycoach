// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QDate>
#include <QWidget>

#include <filesystem>
#include <optional>

// The month calendar of the full stats view (stats.md section 3 "기록 전체 보기", user 2026-11-29; chalkboard
// look 2026-12-06, routine-chalk-3.html). Since 2026-12-06 night the cells are a heatmap like GitHub's: the
// marker ink at four strengths by the day's minutes against the month's busiest day; hovering a day shows its
// minutes and that day's journal (memo and the three review lines). Colours only through Theme, numbers only
// through StatsModel, the journal through core/routine/journal.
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
    static constexpr int levels = 4; // heat steps above "nothing"

    CalendarView(const Theme &theme, const StatsModel &model, QWidget *parent = nullptr);

    /// The user folder whose journal/<day>.json files the tooltips read; none = minutes only.
    void setJournalDir(std::filesystem::path userDir);
    /// The month shown; any day of it will do.
    void setMonth(QDate dayInMonth);
    [[nodiscard]] QDate month() const;
    [[nodiscard]] int minutesOn(QDate day) const;
    /// 0 for a day without practice, else 1..levels: ceil(levels x seconds / the month's busiest day).
    [[nodiscard]] int levelOn(QDate day) const;
    /// "12월 6일 · 10분" and, under it, the day's journal lines when there are any.
    [[nodiscard]] QString tooltipFor(QDate day) const;
    /// The day drawn at a widget point, if any.
    [[nodiscard]] std::optional<QDate> dayAt(QPoint point) const;
    /// Days of the shown month with any practice, and their minutes together (the header's "N일 연습 · N분").
    [[nodiscard]] int practisedDays() const;
    [[nodiscard]] int monthMinutes() const;
    [[nodiscard]] QSize sizeHint() const override;

protected:
    bool event(QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    [[nodiscard]] int headerHeight() const;
    [[nodiscard]] int busiestSeconds() const;
    [[nodiscard]] QRectF cellRect(int row, int column) const;
    void paintHeader(QPainter &painter) const;
    void paintCell(QPainter &painter, QDate day, const QRectF &box) const;

    const Theme *m_theme;
    const StatsModel *m_model;
    QDate m_first; // first day of the shown month
    std::filesystem::path m_journalDir;
};

} // namespace cc::ui
