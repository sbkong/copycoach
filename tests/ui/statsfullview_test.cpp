// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// The full stats view (stats.md section 3, user's sample 2026-11-29): tiles, calendar, chart and lists from a
// seeded store; the empty state without one; month navigation.
#include "core/routine/definition.h"
#include "core/routine/journal.h"
#include "core/routine/state.h"
#include "core/stats/sqlitestore.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/routinetimer.h"
#include "ui/routine/statscalendar.h"
#include "ui/routine/statsfullview.h"
#include "ui/routine/statsmodel.h"
#include "ui/shell/apppaths.h"
#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <catch2/catch_test_macros.hpp>

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QLabel>
#include <QPushButton>
#include <QTest>
#include <QToolButton>

#include <filesystem>
#include <string>

using namespace cc;
using namespace cc::ui;

namespace
{

struct Fixture {
    std::filesystem::path userDir = std::filesystem::temp_directory_path() / "copycoach-tests" / "statsfull";
    AppPaths paths{std::filesystem::path(CC_DATA_DIR), std::filesystem::path(CC_SOUND_DIR), userDir};
    Settings settings{userDir};
    Theme theme;
    RoutineSession session{routine::builtInRoutineDefinition(), routine::RoutineState{}};
    RoutineTimerController timer{settings, session};

    Fixture()
    {
        std::filesystem::create_directories(userDir);
        REQUIRE(theme.load(paths.theme(true)));
    }
};

stats::StatsEvent start(const char *module, const char *mode, nlohmann::json keys)
{
    return {std::string(stats::event::routineModuleStart),
            {{"module", module}, {"mode", mode}, {"keys", std::move(keys)}, {"tempo", 60}}};
}

stats::StatsEvent stop(const char *module, int elapsed)
{
    return {std::string(stats::event::routineModuleStop), {{"module", module}, {"elapsed", elapsed}}};
}

template<typename T>
T *childNamed(const QWidget *root, const QString &accessibleName)
{
    for (T *child : root->findChildren<T *>()) {
        if (child->accessibleName() == accessibleName) {
            return child;
        }
    }
    return nullptr;
}

QString emptyText()
{
    return QStringLiteral("기록이 없습니다. 타이머 시작 시 기록됩니다.");
}

} // namespace

TEST_CASE("stats full view: without records every tile is zero, the lists show the empty sentence, clearing is off")
{
    const Fixture f;
    const StatsModel model(nullptr, f.settings, f.timer);
    StatsFullView view(f.theme, model, f.session.definition(), f.userDir);
    view.show();
    QTest::qWait(20);
    REQUIRE(childNamed<QLabel>(&view, QStringLiteral("오늘"))->text() == QStringLiteral("0분"));
    REQUIRE(childNamed<QLabel>(&view, QStringLiteral("최근 7일"))->text() == QStringLiteral("0분"));
    REQUIRE(childNamed<QLabel>(&view, QStringLiteral("연속 연습"))->text() == QStringLiteral("0일"));
    REQUIRE(childNamed<QLabel>(&view, QStringLiteral("전체"))->text() == QStringLiteral("0회 · 0분"));
    for (const char *title : {"연습 종류별", "오래 안 한 연습", "모드별 기록", "최근 연습"}) {
        REQUIRE(view.listText(QString::fromUtf8(title)) == emptyText());
    }
    REQUIRE_FALSE(childNamed<QPushButton>(&view, QStringLiteral("기록 모두 지우기"))->isEnabled());
    const QDate today = QDate::currentDate();
    REQUIRE(view.calendar()->month() == QDate(today.year(), today.month(), 1));
    REQUIRE(childNamed<QLabel>(&view, QStringLiteral("이번 달 요약"))->text() == QStringLiteral("0일 연습 · 0분"));
    REQUIRE(view.calendar()->levelOn(today) == 0);
    // the month arrows stay where they are whatever the month's name (user 2026-12-06 "간격 유지")
    QToolButton *next = childNamed<QToolButton>(&view, QStringLiteral("다음 달"));
    QToolButton *previous = childNamed<QToolButton>(&view, QStringLiteral("이전 달"));
    const int nextX = next->x();
    for (int i = 0; i < 11; ++i) {
        previous->click();
    }
    QTest::qWait(20);
    REQUIRE(childNamed<QLabel>(&view, QStringLiteral("달력 월"))->text()
            != QStringLiteral("%1년 12월").arg(today.year()));
    REQUIRE(next->x() == nextX);
}

TEST_CASE("stats full view: a seeded store fills the tiles, the calendar, the chart and the four lists")
{
    const Fixture f;
    stats::SqliteStatsStore store;
    REQUIRE(store.open(":memory:"));
    REQUIRE(store.beginSession("routine", "0.1.0-test"));
    store.record(start("02", "diatonic-loop", {"C", "F"}));
    store.record(stop("02", 480));
    store.record(start("01", "diagonal", {"G"}));
    store.record(stop("01", 120));
    const StatsModel model(&store, f.settings, f.timer);
    StatsFullView view(f.theme, model, f.session.definition(), f.userDir);
    view.show();
    QTest::qWait(20);

    REQUIRE(childNamed<QLabel>(&view, QStringLiteral("오늘"))->text() == QStringLiteral("10분"));
    REQUIRE(childNamed<QLabel>(&view, QStringLiteral("최근 7일"))->text() == QStringLiteral("10분"));
    REQUIRE(childNamed<QLabel>(&view, QStringLiteral("연속 연습"))->text() == QStringLiteral("1일"));
    REQUIRE(childNamed<QLabel>(&view, QStringLiteral("전체"))->text() == QStringLiteral("2회 · 10분"));
    REQUIRE(view.calendar()->minutesOn(QDate::currentDate()) == 10);
    REQUIRE(view.calendar()->practisedDays() == 1);
    REQUIRE(childNamed<QLabel>(&view, QStringLiteral("이번 달 요약"))->text() == QStringLiteral("1일 연습 · 10분"));
    // heat: today is the month's busiest day, so the top level; a hover text carries the minutes and the journal
    REQUIRE(view.calendar()->levelOn(QDate::currentDate()) == CalendarView::levels);
    routine::PracticeJournal journal;
    journal.memo = "Fmaj7 3도 손가락 늦음";
    journal.next = "템포 66";
    const std::string today = QDate::currentDate().toString(Qt::ISODate).toStdString();
    REQUIRE(routine::saveJournal(routine::journalPath(f.userDir, today), journal));
    const QString tip = view.calendar()->tooltipFor(QDate::currentDate());
    REQUIRE(tip.startsWith(
        QStringLiteral("%1월 %2일 · 10분").arg(QDate::currentDate().month()).arg(QDate::currentDate().day())));
    REQUIRE(tip.contains(QStringLiteral("메모: Fmaj7 3도 손가락 늦음")));
    REQUIRE(tip.contains(QStringLiteral("다음에 할 것: 템포 66")));
    REQUIRE_FALSE(tip.contains(QStringLiteral("잘된 것")));
    REQUIRE(std::filesystem::remove(routine::journalPath(f.userDir, today)));

    const QString perModule = view.listText(QStringLiteral("연습 종류별"));
    REQUIRE(perModule.contains(QStringLiteral("스케일 · 2분 · 1회 · 20 %")));
    REQUIRE(perModule.contains(QStringLiteral("쉘 + 드롭 2 · 8분 · 1회 · 80 %")));
    const QString again = view.listText(QStringLiteral("오래 안 한 연습"));
    REQUIRE(again.contains(QStringLiteral("트라이어드 · 아직 한 번도 안 함")));
    REQUIRE(
        again.contains(QStringLiteral("키 D♭ · D · E♭ · E · G♭ · A♭ · A · B♭ · B · 28일 동안 안 함"))); // ♭ on screen
    const QString perMode = view.listText(QStringLiteral("모드별 기록"));
    REQUIRE(perMode.startsWith(QStringLiteral("스케일 · 대각선 · 2분 · 1회 · 마디 ")) == false);
    REQUIRE(perMode.startsWith(QStringLiteral("스케일 · 대각선 · 2분 · 1회 · 마지막 "))); // newest first
    REQUIRE(perMode.contains(QStringLiteral("쉘 + 드롭 2 · 다이어토닉 루프 · 8분 · 1회 · 마지막 ")));
    const QStringList recent = view.listText(QStringLiteral("최근 연습")).split(QLatin1Char('\n'));
    REQUIRE(recent.size() == 2);
    REQUIRE(recent[0].contains(QStringLiteral(" · 스케일 · 대각선 · 키 G · 2분")));
    REQUIRE(recent[1].contains(QStringLiteral(" · 쉘 + 드롭 2 · 다이어토닉 루프 · 키 C · F · 8분")));
    REQUIRE(childNamed<QPushButton>(&view, QStringLiteral("기록 모두 지우기"))->isEnabled());

    // Month navigation: back one month, then "이번 달" returns.
    const QDate shown = view.calendar()->month();
    childNamed<QToolButton>(&view, QStringLiteral("이전 달"))->click();
    REQUIRE(view.calendar()->month() == shown.addMonths(-1));
    REQUIRE(childNamed<QLabel>(&view, QStringLiteral("달력 월"))->text()
            == QStringLiteral("%1년 %2월").arg(shown.addMonths(-1).year()).arg(shown.addMonths(-1).month()));
    for (QToolButton *button : view.findChildren<QToolButton *>()) {
        if (button->text() == QStringLiteral("이번 달")) {
            button->click();
        }
    }
    REQUIRE(view.calendar()->month() == shown);

    view.resize(1588, 1000); // the central area of a 1080p window: a look at the layout, like the e2e shots
    QTest::qWait(50);
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    REQUIRE(view.grab().save(shots.filePath(QStringLiteral("stats-full.png"))));
}
