// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/stats/reader.h"

#include <QWidget>

#include <filesystem>
#include <string>
#include <vector>

class QLabel;
class QLayout;
class QPushButton;
class QVBoxLayout;

// The full stats view (stats.md section 3 "기록 전체 보기"; layout from the user's sample, 2026-11-29; the
// chalkboard look 2026-12-06, routine-chalk-3.html: no boxes, a rule under each tile and section, marker
// numbers): the popup behind the journal's 연습 기록 link. Four tiles (today, last 7 days, streak,
// everything), the month calendar, the 14-day chart, then lists per module, what to do again, per module and
// mode, and the latest runs. One button clears everything; the shell asks before it does.
namespace cc::routine
{
struct RoutineDefinition;
}

namespace cc::ui
{

class CalendarView;
class StatsModel;
class Theme;

class StatsFullView final : public QWidget
{
    Q_OBJECT
public:
    /// `userDir` is where journal/<day>.json lives, for the calendar's tooltips.
    StatsFullView(const Theme &theme,
                  const StatsModel &model,
                  const routine::RoutineDefinition &definition,
                  std::filesystem::path userDir,
                  QWidget *parent = nullptr);

    [[nodiscard]] CalendarView *calendar() const;
    /// The text of one list section by its title ("최근 연습" ...), for tests.
    [[nodiscard]] QString listText(const QString &title) const;

signals:
    void clearRequested();

private:
    struct Tile {
        QLabel *value = nullptr;
    };
    struct ListSection {
        QString title;
        QLabel *body = nullptr;
    };

    void buildTiles();
    void buildCalendar();
    [[nodiscard]] QLayout *buildMonthHeader();
    void buildLists();
    [[nodiscard]] QLabel *addList(const QString &title);
    void sync();
    void syncTiles();
    void syncCalendarHeader();
    void syncLists();
    void setList(const QString &title, const QStringList &lines);
    [[nodiscard]] QStringList perModuleLines() const;
    [[nodiscard]] QStringList suggestionLines() const;
    [[nodiscard]] QStringList perModeLines() const;
    [[nodiscard]] QStringList recentLines() const;
    [[nodiscard]] QString moduleName(const std::string &id) const;
    [[nodiscard]] QString modeName(const std::string &moduleId, const std::string &modeId) const;
    void applyTheme();

    const Theme *m_theme;
    const StatsModel *m_model;
    const routine::RoutineDefinition *m_definition;
    QWidget *m_content;
    QVBoxLayout *m_layout; // of m_content
    std::vector<Tile> m_tiles;
    CalendarView *m_calendar = nullptr;
    QLabel *m_monthLabel = nullptr;
    QLabel *m_monthSummary = nullptr;
    std::vector<ListSection> m_lists;
    QPushButton *m_clear = nullptr;
};

} // namespace cc::ui
