// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// The 오늘 할 것 dock (design review 10, N 칠판): module rows with their check, minutes and help, the journal.
#include "core/routine/definition.h"
#include "core/routine/journal.h"
#include "core/routine/state.h"
#include "generated/settingkeys.h"
#include "ui/routine/routinehelp.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/routinetimer.h"
#include "ui/routine/statsmodel.h"
#include "ui/routine/todaypanel.h"
#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <catch2/catch_test_macros.hpp>

#include <QAction>
#include <QCheckBox>
#include <QLabel>
#include <QMenu>
#include <QPlainTextEdit>
#include <QSignalSpy>
#include <QTest>
#include <QTextDocument>
#include <QToolButton>

#include <filesystem>

using namespace cc;
using namespace cc::ui;

namespace
{

routine::RoutineState loopState()
{
    routine::RoutineState state;
    state.moduleId = "02";
    state.modeId = "diatonic-loop";
    return state;
}

struct Fixture {
    std::filesystem::path userDir = std::filesystem::temp_directory_path() / "copycoach-tests" / "todaypanel";
    Settings settings{userDir};
    Theme theme;
    RoutineSession session{routine::builtInRoutineDefinition(), loopState()};
    RoutineTimerController timer{settings, session};
    StatsModel stats{nullptr, settings, timer};
    TodaySources sources{&settings, &session, &timer, &stats, userDir, nullptr};

    Fixture()
    {
        std::filesystem::remove_all(userDir);
        std::filesystem::create_directories(userDir);
        REQUIRE(theme.load(std::filesystem::path(CC_DATA_DIR) / "ui" / "theme-dark.json"));
    }
};

} // namespace

TEST_CASE("today panel: the rows follow the session and the timer, and write the two practice settings")
{
    Fixture f;
    TodayPanel panel(f.theme, f.sources);
    panel.show();
    QTest::qWait(20);
    // the current module is bold (no ▶, user 2026-12-06) and carries its elapsed time; names carry no number and
    // each has its "?" with the module's whole text (user 2026-12-06)
    REQUIRE(panel.nameButton(1)->text() == QStringLiteral("쉘 + 드롭 2"));
    REQUIRE(panel.nameButton(1)->font().bold());
    REQUIRE_FALSE(panel.nameButton(0)->font().bold());
    REQUIRE(panel.nameButton(0)->text() == QStringLiteral("스케일"));
    REQUIRE(panel.timeText(1) == QStringLiteral("00:00 /"));
    REQUIRE(panel.timeText(0).isEmpty());
    REQUIRE(panel.helpButton(1)->property("helpText").toString() == moduleHelp("02"));
    REQUIRE(panel.helpButton(0)->property("helpText").toString() == moduleHelp("01"));
    QSignalSpy help(&panel, &TodayPanel::helpRequested); // the "?" asks the shell for the help window (2026-12-07)
    panel.helpButton(0)->click();
    REQUIRE(help.count() == 1);
    REQUIRE(help.first().first().toString() == QStringLiteral("01"));
    // a click on a name enters that module
    panel.nameButton(2)->click();
    QTest::qWait(20);
    REQUIRE(f.session.state().moduleId == "03");
    REQUIRE(panel.nameButton(2)->font().bold());
    REQUIRE_FALSE(panel.nameButton(1)->font().bold());
    // the check, the name, its "?", the elapsed time and the minutes share one line height (user 2026-12-06)
    REQUIRE(panel.nameButton(1)->height() == panel.helpButton(1)->height());
    REQUIRE(panel.minutesButton(1)->height() == panel.helpButton(1)->height());
    // minutes: a dashed number with a menu (routine-chalk.html); the same value as 환경설정 › 연습, both ways
    REQUIRE(panel.minutesButton(2)->minutes() == 10);
    REQUIRE(panel.minutesButton(2)->text() == QStringLiteral("10:00")); // the clock format (2026-12-07)
    QAction *fifteen = nullptr;
    for (QAction *action : panel.minutesButton(2)->menu()->actions()) {
        fifteen = action->data().toInt() == 15 ? action : fifteen;
    }
    REQUIRE(fifteen != nullptr);
    fifteen->trigger();
    // stored by module id since 2026-12-10 (rudiment.md section 9-2)
    REQUIRE(f.settings.value(setting::Key::PracticeTimerMinutes)
            == nlohmann::json({{"01", 10}, {"02", 10}, {"03", 15}, {"05", 5}, {"06", 10}, {"07", 10}}));
    REQUIRE(f.timer.lengthSeconds(2) == 15 * 60);
    f.settings.setValue(setting::Key::PracticeTimerMinutes, nlohmann::json({5, 10, 15})); // an older file's array
    REQUIRE(panel.minutesButton(0)->minutes() == 5);
    REQUIRE(panel.minutesButton(3)->minutes() == 5); // the array has no fourth value: the rudiment's default
    // The dock lists the routine's modules only (user 2026-12-11: the checks live in the edit dialog). A module
    // that practice.module-enabled leaves out has no row; the rudiment module is left out by default.
    REQUIRE_FALSE(panel.findChild<QCheckBox *>() != nullptr);
    REQUIRE_FALSE(panel.rowBox(0)->isHidden());
    REQUIRE(panel.rowBox(3)->isHidden());
    f.settings.setValue(setting::Key::PracticeModuleEnabled, nlohmann::json({true, false, true})); // an older file
    REQUIRE_FALSE(panel.rowBox(0)->isHidden());
    REQUIRE(panel.rowBox(1)->isHidden());
    REQUIRE(panel.rowBox(3)->isHidden()); // the array has no fourth value: the default, left out
    f.settings.setValue(
        setting::Key::PracticeModuleEnabled,
        nlohmann::json({{"01", true}, {"02", false}, {"03", true}, {"05", true}, {"06", false}, {"07", false}}));
    REQUIRE_FALSE(panel.rowBox(3)->isHidden());
    // the fourth row is the rudiment module "05": an id is not its place (rudiment.md section 9-1)
    REQUIRE(panel.nameButton(3)->text() == QStringLiteral("루디먼트"));
    panel.nameButton(3)->click();
    REQUIRE(f.session.state().moduleId == "05");
    REQUIRE(f.timer.lengthSeconds(3) == 5 * 60);
    // the module on screen keeps its row even when it is not in the routine (a shortcut can open any module)
    f.session.setModule("02");
    REQUIRE_FALSE(panel.rowBox(1)->isHidden());
    f.session.setModule("03"); // back where the rest of this test expects the session
    REQUIRE(panel.rowBox(1)->isHidden());
    // a finished segment shows its time with a check
    f.timer.toggle();
    f.timer.advance(15 * 60);
    QTest::qWait(20);
    REQUIRE(panel.timeText(2) == QStringLiteral("15:00 ✓"));
}

TEST_CASE("today panel: the journal is saved after a pause in typing and read back for the same day")
{
    const Fixture f;
    {
        TodayPanel panel(f.theme, f.sources);
        panel.show();
        QPlainTextEdit *memo = nullptr;
        QPlainTextEdit *next = nullptr;
        const auto fields = panel.findChildren<QPlainTextEdit *>();
        for (QPlainTextEdit *edit : fields) {
            memo = edit->accessibleName() == QStringLiteral("연습 메모") ? edit : memo;
            next = edit->accessibleName() == QStringLiteral("돌아보기 다음에 할 것") ? edit : next;
        }
        REQUIRE(fields.size() == 4); // 메모 · 잘된 것 · 아쉬운 것 · 다음에 할 것: the same box (user 2026-12-07)
        REQUIRE(memo != nullptr);
        REQUIRE(next != nullptr);
        REQUIRE(memo->height() == next->height()); // two lines each while empty
        REQUIRE(memo->toPlainText().isEmpty());
        memo->setPlainText(QStringLiteral("Fmaj7 → Bm7b5 자리 3도 손가락 늦음"));
        next->setPlainText(QStringLiteral("♩ 66부터"));
        const int twoLines = next->height();
        memo->appendPlainText(QStringLiteral("둘째 줄"));
        memo->appendPlainText(QStringLiteral("셋째 줄"));
        QTest::qWait(20);
        REQUIRE(memo->height() > twoLines); // the box grows with its lines (user 2026-12-07)
        memo->setPlainText(QStringLiteral("Fmaj7 → Bm7b5 자리 3도 손가락 늦음"));
        QTest::qWait(20);
        REQUIRE(memo->height() == twoLines); // and shrinks back, never under two lines
        REQUIRE_FALSE(std::filesystem::exists(panel.journalPath())); // not yet: 0.6 s after the last keystroke
        QTest::qWait(800);
        REQUIRE(std::filesystem::exists(panel.journalPath()));
        const auto saved = routine::loadJournal(panel.journalPath());
        REQUIRE(saved.has_value());
        REQUIRE(saved->memo == "Fmaj7 → Bm7b5 자리 3도 손가락 늦음");
        REQUIRE(saved->next == "♩ 66부터");
    }
    const TodayPanel again(f.theme, f.sources);
    REQUIRE(again.journal().memo == "Fmaj7 → Bm7b5 자리 3도 손가락 늦음");
    REQUIRE(again.journal().next == "♩ 66부터");
    REQUIRE(again.journal().good.empty());
}
