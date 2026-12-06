// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/routine/journal.h"

#include <QTimer>
#include <QWidget>

#include <array>
#include <filesystem>
#include <string>

class QAction;
class QCheckBox;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;
class QToolButton;
class QVBoxLayout;

// The right column of the chalkboard (design review 10, user 2026-12-05 N 칠판, dock.today): 오늘 할 것, one row
// per module — a check for "today includes it" (practice.module-enabled), its name (a click enters it), the
// minutes (practice.timer-minutes, the same value as 환경설정 › 연습), "✓" once its segment is done, "▶" and the
// elapsed time on the current one, and under the current one the module's one-sentence help with its "?"
// (request 7). Then 연습 일지 (request 3): a memo while practising, the review afterwards, this week's days.
// The journal is one JSON file per day (core/routine/journal); edits are saved 0.6 s after the last keystroke.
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
};

class TodayPanel final : public QWidget
{
    Q_OBJECT
public:
    static constexpr int moduleCount = 3;

    TodayPanel(const Theme &theme, const TodaySources &sources, QWidget *parent = nullptr);

    [[nodiscard]] QCheckBox *includeBox(int module) const;
    [[nodiscard]] QSpinBox *minutesBox(int module) const;
    [[nodiscard]] QToolButton *nameButton(int module) const;
    [[nodiscard]] QString timeText(int module) const;
    [[nodiscard]] QString tipText() const; // the current module's sentence
    [[nodiscard]] QString weekText() const;
    [[nodiscard]] const std::filesystem::path &journalPath() const;
    [[nodiscard]] routine::PracticeJournal journal() const; // what the fields hold now
    void saveNow(); // flushes a pending save (closing, tests)

signals:
    void journalError(const QString &message);

private:
    struct Row {
        QCheckBox *include = nullptr;
        QToolButton *name = nullptr;
        QLabel *mode = nullptr; // the current module's mode under its name
        QLabel *elapsed = nullptr; // "03:20 /" on the current module, "10:00 ✓" when done
        QSpinBox *minutes = nullptr;
        QWidget *tip = nullptr; // the help sentence + "?", current module only
        QLabel *tipText = nullptr;
        QToolButton *tipMore = nullptr;
    };

    void buildList(QVBoxLayout *into);
    Row buildRow(QVBoxLayout *into, int module);
    void buildNameColumn(Row &row, QHBoxLayout *line, const QString &id, const QString &name);
    void buildMinutesBox(Row &row, const QString &id);
    void buildTipRow(Row &row, QVBoxLayout *into, const QString &id);
    void buildJournal(QVBoxLayout *into, QAction *statsFull);
    void buildMemo(QVBoxLayout *into);
    void buildReview(QVBoxLayout *into);
    void buildWeekRow(QVBoxLayout *into);
    void connectSources();
    void syncRows();
    void syncRow(int module);
    void syncRowTime(const Row &row, int module, bool current, const QString &id);
    void syncWeek();
    void writeEnabled();
    void writeMinutes();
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
    QLineEdit *m_good = nullptr;
    QLineEdit *m_bad = nullptr;
    QLineEdit *m_next = nullptr;
    QLabel *m_week = nullptr;
    QTimer m_save;
    bool m_loading = false; // filling the fields from the file must not write it back
};

} // namespace cc::ui
