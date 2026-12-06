// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// 오늘 조정 (user 2026-12-06): two keys paired with two scale modes, the modes and options per module, the two
// practice settings; the session follows the pairing when the key changes, and a new day returns to the plan.
#include "core/routine/definition.h"
#include "core/routine/state.h"
#include "generated/settingkeys.h"
#include "ui/routine/adjustdialog.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/routinetimer.h"
#include "ui/shell/settings.h"
#include "ui/theme/segmentframe.h"
#include "ui/theme/theme.h"

#include <catch2/catch_test_macros.hpp>

#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QSpinBox>
#include <QTest>
#include <QToolButton>

#include <filesystem>

using namespace cc;
using namespace cc::ui;

namespace
{

constexpr theory::PitchClass pitchC = 0;
constexpr theory::PitchClass pitchD = 2;
constexpr theory::PitchClass pitchF = 5;
constexpr theory::PitchClass pitchGb = 6;
constexpr theory::PitchClass pitchB = 11;

routine::RoutineState scaleState()
{
    routine::RoutineState state;
    state.moduleId = "01";
    state.modeId = "diagonal";
    state.keys = {pitchC, pitchF};
    return state;
}

struct Fixture {
    std::filesystem::path userDir = std::filesystem::temp_directory_path() / "copycoach-tests" / "adjustdialog";
    Settings settings{userDir};
    Theme theme;
    RoutineSession session{routine::builtInRoutineDefinition(), scaleState()};
    RoutineTimerController timer{settings, session};

    Fixture()
    {
        std::filesystem::remove_all(userDir);
        std::filesystem::create_directories(userDir);
        REQUIRE(theme.load(std::filesystem::path(CC_DATA_DIR) / "ui" / "theme-dark.json"));
    }
};

QToolButton *buttonValued(const SegmentFrame *frame, const QString &value)
{
    for (QToolButton *button : frame->buttons()) {
        if (button->property("value").toString() == value) {
            return button;
        }
    }
    return nullptr;
}

} // namespace

TEST_CASE("adjust dialog: two keys pair with two scale modes, the session follows the pairing by key")
{
    Fixture f;
    AdjustDialog dialog(f.theme, f.settings, f.session, f.timer);
    dialog.show();
    QTest::qWait(20);
    // the state's keys and module 01's live options are in the controls
    REQUIRE(dialog.keyFrame()->checkedButtons().size() == 2);
    REQUIRE(dialog.scaleModeFrame() != nullptr);
    REQUIRE(dialog.scaleModeFrame()->checkedButtons().size() == 1); // the one "mode" option so far
    REQUIRE(dialog.includeBox(0)->isChecked());
    REQUIRE(dialog.minutesBox(0)->value() == 10);
    // G♭ and B, 도리안 for the first and 리디안 for the second; a third key pushes the oldest out
    for (QToolButton *button : dialog.keyFrame()->buttons()) {
        button->setChecked(false);
    }
    buttonValued(dialog.keyFrame(), QString::number(pitchGb))->setChecked(true);
    buttonValued(dialog.keyFrame(), QString::number(pitchB))->setChecked(true);
    buttonValued(dialog.keyFrame(), QString::number(pitchD))->setChecked(true);
    REQUIRE(dialog.keyFrame()->checkedButtons().size() == 2);
    REQUIRE(dialog.adjustment().keys == std::vector<theory::PitchClass>{pitchB, pitchD});
    buttonValued(dialog.keyFrame(), QString::number(pitchD))->setChecked(false);
    buttonValued(dialog.keyFrame(), QString::number(pitchGb))->setChecked(true);
    REQUIRE(dialog.adjustment().keys == std::vector<theory::PitchClass>{pitchB, pitchGb});
    for (QToolButton *button : dialog.scaleModeFrame()->buttons()) {
        button->setChecked(false);
    }
    buttonValued(dialog.scaleModeFrame(), QStringLiteral("2"))->setChecked(true);
    buttonValued(dialog.scaleModeFrame(), QStringLiteral("4"))->setChecked(true);
    dialog.minutesBox(0)->setValue(15);
    dialog.includeBox(2)->setChecked(false);
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots")); // for eyes, not pixels
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    REQUIRE(dialog.grab().save(shots.filePath(QStringLiteral("adjust-dialog.png"))));
    const TodayAdjustment adjustment = dialog.adjustment();
    REQUIRE(adjustment.scaleModeByKey.at(pitchB) == "2");
    REQUIRE(adjustment.scaleModeByKey.at(pitchGb) == "4");
    REQUIRE(adjustment.moduleModes.at("02") == "diatonic-loop");
    REQUIRE(adjustment.modeOptions.at("closed").at("cycle") == "2-7");
    dialog.accept();
    // the session: keys, the first key's mode live, the other key's mode when it comes up
    REQUIRE(f.session.state().keys == std::vector<theory::PitchClass>{pitchB, pitchGb});
    REQUIRE(f.session.state().currentKey == pitchB);
    REQUIRE(f.session.state().options.at("mode") == "2");
    f.session.setCurrentKey(pitchGb);
    REQUIRE(f.session.state().options.at("mode") == "4");
    f.session.setCurrentKey(pitchB);
    REQUIRE(f.session.state().options.at("mode") == "2");
    REQUIRE(f.session.state().day == RoutineSession::localDay());
    REQUIRE(f.settings.value(setting::Key::PracticeTimerMinutes) == nlohmann::json({15, 10, 10}));
    REQUIRE(f.settings.value(setting::Key::PracticeModuleEnabled) == nlohmann::json({true, true, false}));
    // the plan button: the weekday's keys and one scale mode back into the controls
    AdjustDialog again(f.theme, f.settings, f.session, f.timer);
    REQUIRE(again.scaleModeFrame()->checkedButtons().size() == 2);
    again.loadPlan();
    const theory::WeekdayPlan &plan = f.session.todayPlan();
    REQUIRE(again.adjustment().keys == std::vector<theory::PitchClass>{plan.keys[0], plan.keys[1]});
    if (!plan.review) {
        REQUIRE(again.scaleModeFrame()->checkedButtons().size() == 1);
        REQUIRE(again.adjustment().scaleModeByKey.at(plan.keys[1]) == std::to_string(plan.mode));
    }
}

TEST_CASE("adjust dialog: a chosen mode per module sticks, and the plan comes back on a new day")
{
    Fixture f;
    AdjustDialog dialog(f.theme, f.settings, f.session, f.timer);
    REQUIRE(dialog.modeFrame("02") != nullptr);
    buttonValued(dialog.modeFrame("02"), QStringLiteral("secondary-dominant"))->setChecked(true);
    QTest::qWait(10);
    REQUIRE(dialog.optionFrame("02", "upper") != nullptr); // the options follow the mode shown
    // switching back and forth leaves one set of rows (user 2026-12-06: the old rows stayed painted)
    const auto frames = [&dialog] {
        return dialog.findChildren<SegmentFrame *>().size();
    };
    const auto before = frames();
    buttonValued(dialog.modeFrame("02"), QStringLiteral("diatonic-loop"))->setChecked(true);
    QTest::qWait(10);
    buttonValued(dialog.modeFrame("02"), QStringLiteral("secondary-dominant"))->setChecked(true);
    QTest::qWait(10);
    REQUIRE(frames() == before);
    REQUIRE(dialog.optionFrame("02", "upper")->buttons().size() == 3);
    buttonValued(dialog.optionFrame("02", "upper"), QStringLiteral("chromatic"))->setChecked(true);
    dialog.accept();
    f.session.setModule("02");
    REQUIRE(f.session.state().modeId == "secondary-dominant");
    REQUIRE(f.session.state().options.at("upper") == "chromatic");
    // another day: the weekday plan's keys and scale mode, the pairing gone
    f.session.applyTodayPlan();
    const theory::WeekdayPlan &plan = f.session.todayPlan();
    REQUIRE(f.session.state().keys == std::vector<theory::PitchClass>{plan.keys[0], plan.keys[1]});
    REQUIRE(f.session.state().scaleModeByKey.empty());
    if (!plan.review) {
        REQUIRE(f.session.state().modeOptions.at("diagonal").at("mode") == std::to_string(plan.mode));
    }
    // the state round-trips with the new fields
    const auto path = f.userDir / "routine-state.json";
    REQUIRE(routine::saveRoutineState(path, f.session.state()));
    const auto loaded = routine::loadRoutineState(path);
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->day == RoutineSession::localDay());
    REQUIRE(loaded->moduleModes.at("02") == "secondary-dominant");
}
