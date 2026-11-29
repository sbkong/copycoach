// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// The routine timeline as a line of music (user 2026-11-29, mockup A): the engine's score with one chord symbol
// per slot, notation or TAB per view.routine-staff, the playhead line on the selected slot while stopped, a
// click selecting the slot and a double click asking to seek. A screenshot lands in <build>/shots/.
#include "core/routine/definition.h"
#include "core/routine/state.h"
#include "generated/settingkeys.h"
#include "ui/routine/routinescore.h"
#include "ui/routine/routinesession.h"
#include "ui/score/scoredocument.h"
#include "ui/score/scoreview.h"
#include "ui/shell/apppaths.h"
#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <catch2/catch_test_macros.hpp>

#include <QCoreApplication>
#include <QDir>
#include <QSignalSpy>
#include <QTest>

#include <filesystem>
#include <string>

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
    std::filesystem::path userDir = std::filesystem::temp_directory_path() / "copycoach-tests" / "routinescore";
    AppPaths paths{std::filesystem::path(CC_DATA_DIR),
                   std::filesystem::path(CC_SOUND_DIR),
                   userDir,
                   std::filesystem::path(CC_VEROVIO_DATA_DIR)};
    Settings settings{userDir};
    Theme theme;
    RoutineSession session{routine::builtInRoutineDefinition(), loopState()};

    Fixture()
    {
        std::filesystem::create_directories(userDir);
        REQUIRE(theme.load(paths.theme(true)));
    }
};

constexpr int stripWidth = 1588; // the central area of a 1080p window

QPoint centreOfMeasure(ScoreView &view, const model::Score &score, std::size_t measure)
{
    const auto box = view.rectFor("m-" + score.measures[measure].id);
    REQUIRE(box.has_value());
    return box.value_or(QRectF()).center().toPoint();
}

} // namespace

TEST_CASE("routine score strip: the loop's bars carry their chord symbols, the line stands on the selected slot")
{
    Fixture f;
    RoutineScoreStrip strip(f.theme, f.settings, f.session, f.paths.verovioDir());
    strip.resize(stripWidth, 300);
    strip.show();
    QTest::qWait(50);
    ScoreView &view = *strip.view();
    REQUIRE(view.hasScore());
    const model::Score &score = view.score();
    const std::vector<Slot> &slotList = f.session.slotList();
    REQUIRE(slotList.size() == 8);
    for (std::size_t i = 0; i < slotList.size(); ++i) {
        const auto measure = static_cast<std::size_t>(f.session.measureOfSlot(static_cast<int>(i)));
        REQUIRE(score.measures[measure].chords.size() == 1);
        REQUIRE(score.measures[measure].chords.front().text == slotList[i].name.toStdString());
    }
    // notation only by default: no TAB staff, no brace
    REQUIRE_FALSE(strip.tabShown());
    REQUIRE_FALSE(view.document().mei().contains("tab.guitar"));
    REQUIRE(view.document().mei().contains("shape=\"G\""));
    // one strip, as tall as its page, no scroll bars
    REQUIRE(strip.height() > 60);
    REQUIRE(strip.height() < 400);
    REQUIRE(view.verticalScrollBarPolicy() == Qt::ScrollBarAlwaysOff);
    // stopped: the playhead line marks the selected slot's first bar
    f.session.setSelectedSlot(2);
    REQUIRE(view.session().playheadTick
            == score.measureStartTick(static_cast<std::size_t>(f.session.measureOfSlot(2))));
    strip.setPlayheadTick(score.measureStartTick(5) + 10);
    REQUIRE(view.session().playheadTick == score.measureStartTick(5) + 10);
    strip.setPlayheadTick(std::nullopt);
    REQUIRE(view.session().playheadTick
            == score.measureStartTick(static_cast<std::size_t>(f.session.measureOfSlot(2))));

    // click = select, double click = seek; no editor cursor, no focus
    QSignalSpy seeks(&strip, &RoutineScoreStrip::seekRequested);
    const QPoint third = centreOfMeasure(view, score, static_cast<std::size_t>(f.session.measureOfSlot(3)));
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, third);
    REQUIRE(f.session.selectedSlot() == 3);
    REQUIRE_FALSE(view.beatCursor().has_value());
    REQUIRE(view.focusPolicy() == Qt::NoFocus);
    QTest::mouseDClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, third);
    REQUIRE(seeks.count() == 1);
    REQUIRE(seeks.first().first().toInt() == 3);

    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    REQUIRE(strip.grab().save(shots.filePath(QStringLiteral("routine-score-notation.png"))));
}

TEST_CASE("routine score strip: 타브 switches the staff and a scale run names itself once")
{
    Fixture f;
    RoutineScoreStrip strip(f.theme, f.settings, f.session, f.paths.verovioDir());
    strip.resize(stripWidth, 300);
    strip.show();
    QTest::qWait(50);
    f.settings.setValue(setting::Key::ViewRoutineStaff, QStringLiteral("tab"));
    REQUIRE(strip.tabShown());
    const std::string &mei = strip.view()->document().mei();
    REQUIRE(mei.contains("tab.guitar"));
    REQUIRE_FALSE(mei.contains("shape=\"G\""));
    REQUIRE(strip.view()->rectFor("b-" + strip.view()->score().measures[0].beats[0].id).has_value());
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(strip.grab().save(shots.filePath(QStringLiteral("routine-score-tab.png"))));

    f.settings.setValue(setting::Key::ViewRoutineStaff, QStringLiteral("notation"));
    f.session.setModule("01"); // the scale run: one caption on its first bar, nothing on the rest
    QTest::qWait(20);
    const model::Score &score = strip.view()->score();
    REQUIRE(score.measures.size() > 1);
    REQUIRE(score.measures[0].chords.size() == 1);
    REQUIRE(score.measures[0].chords.front().text == f.session.slotList().front().name.toStdString());
    REQUIRE(score.measures[1].chords.empty());
    REQUIRE(strip.grab().save(shots.filePath(QStringLiteral("routine-score-scale.png"))));
}
