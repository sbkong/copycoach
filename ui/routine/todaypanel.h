// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/routine/definition.h"
#include "core/routine/journal.h"

#include <QTimer>
#include <QToolButton>
#include <QWidget>

#include <array>
#include <filesystem>
#include <string>

class QAction;
class QCheckBox;
class QHBoxLayout;
class QLabel;
class QPlainTextEdit;
class QVBoxLayout;

// The left column of the chalkboard (design review 10, user 2026-12-05 N 칠판, dock.today; left since
// 2026-12-06): 오늘 할 것, one row per module — a check for "today includes it" (practice.module-enabled), its
// name without the 01/02/03 number (a click enters it), a "?" with the module's text (user 2026-12-06: the mark
// only, no sentence on screen), the minutes (practice.timer-minutes, the same value as 환경설정 › 연습), "✓"
// once its segment is done, "▶" and the elapsed time on the current one. Then 연습 일지 (request 3): a memo
// while practising, the review afterwards, this week's days, and the weekday line ("목요일 루틴"). The journal
// is one JSON file per day (core/routine/journal); edits are saved 0.6 s after the last keystroke.
namespace cc::ui
{

class RoutineSession;
class RoutineTimerController;
class Settings;
class StatsModel;
class Theme;

/// What the dock reads and writes; the shell fills it, tests fill what they need.
struct TodaySources {
    Settings *settings = nullptr;
    RoutineSession *session = nullptr;
    RoutineTimerController *timer = nullptr;
    const StatsModel *stats = nullptr;
    std::filesystem::path userDir; // journal/<day>.json lives under it
    QAction *statsFull = nullptr; // the "연습 기록" link; nullptr = no link
    QAction *adjust = nullptr; // routine.today.adjust behind the [편집] button; nullptr = no button
};

/// "10:00" with a dashed marker underline (routine-chalk.html: a number you click, not a box); its menu holds
/// the usual lengths.
class MinutesButton final : public QToolButton
{
    Q_OBJECT
public:
    explicit MinutesButton(const Theme &theme, QWidget *parent = nullptr);

    void setMinutes(int minutes);
    [[nodiscard]] int minutes() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    const Theme *m_theme;
    int m_minutes = 0;
};

class TodayPanel final : public QWidget
{
    Q_OBJECT
public:
    static constexpr int moduleCount = routine::moduleCount;

    TodayPanel(const Theme &theme, const TodaySources &sources, QWidget *parent = nullptr);

    [[nodiscard]] QWidget *rowBox(int module) const; // the module's row; hidden when it is not in the routine
    [[nodiscard]] MinutesButton *minutesButton(int module) const;
    [[nodiscard]] QToolButton *nameButton(int module) const;
    [[nodiscard]] QToolButton *helpButton(int module) const; // its "helpTopic" property is the module id
    [[nodiscard]] QString timeText(int module) const;
    [[nodiscard]] const std::filesystem::path &journalPath() const;
    [[nodiscard]] routine::PracticeJournal journal() const; // what the fields hold now
    void saveNow(); // flushes a pending save (closing, tests)

signals:
    void journalError(const QString &message);
    /// A "?" was clicked: the shell shows the topic in the help window (2026-12-07).
    void helpRequested(const QString &topic);

private:
    struct Row {
        QWidget *box = nullptr; // the row and its rule: hidden for a module that is not in the routine
        QToolButton *name = nullptr;
        QLabel *mode = nullptr; // the current module's mode under its name
        QLabel *elapsed = nullptr; // "03:20 /" on the current module, "10:00 ✓" when done
        MinutesButton *minutes = nullptr;
        QToolButton *help = nullptr; // "?" right of the name: the module's whole text in a balloon
    };

    void buildList(QVBoxLayout *into, QAction *adjust);
    Row buildRow(QVBoxLayout *into, int module);
    void buildNameColumn(Row &row, QHBoxLayout *line, const QString &id, const QString &name);
    void buildMinutesButton(Row &row, int module, const QString &id);
    void buildJournal(QVBoxLayout *into, QAction *statsFull);
    void buildMemo(QVBoxLayout *into);
    void buildReview(QVBoxLayout *into);
    QPlainTextEdit *journalField(const QString &placeholder, const QString &name);
    void connectSources();
    void syncRows();
    void syncRow(int module);
    void syncRowTime(const Row &row, int module, bool current);
    [[nodiscard]] int rowHeight() const;
    void writeMinutes(int module, int minutes);
    void loadJournal();
    void scheduleSave();

    const Theme *m_theme;
    Settings *m_settings;
    RoutineSession *m_session;
    RoutineTimerController *m_timer;
    const StatsModel *m_stats;
    std::filesystem::path m_journalPath;
    std::array<Row, moduleCount> m_rows;
    QPlainTextEdit *m_memo = nullptr;
    QPlainTextEdit *m_good = nullptr; // the three review fields: the memo's box, four lines each
    QPlainTextEdit *m_bad = nullptr;
    QPlainTextEdit *m_next = nullptr;
    QTimer m_save;
    bool m_loading = false; // filling the fields from the file must not write it back
};

} // namespace cc::ui
