// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// Shell smoke test on the offscreen platform: the window builds from the registry, docks carry their panel ids,
// workspaces switch, panel maximize / restore works, actions drive the session.
#include "core/media/audiofile.h"
#include "core/model/duration.h"
#include "core/predict/chordminimodel.h"
#include "core/project/predictioncache.h"
#include "core/separation/roformer.h"
#include "core/separation/spleetermodel.h"
#include "core/stats/event.h"
#include "core/theory/pitch.h"
#include "generated/actionids.h"
#include "generated/panelids.h"
#include "ui/audio/audioservice.h"
#include "ui/copy/audiotrackview.h"
#include "ui/copy/copybottomdock.h"
#include "ui/copy/noteroll.h"
#include "ui/copy/stemmixer.h"
#include "ui/jobs/jobservice.h"
#include "ui/keyboard/keyboardstrip.h"
#include "ui/prefs/inlinemessage.h"
#include "ui/routine/helpoverlay.h"
#include "ui/routine/inspectorpanel.h"
#include "ui/routine/instrumentpanel.h"
#include "ui/routine/modulehead.h"
#include "ui/routine/optionnames.h"
#include "ui/routine/pickbar.h"
#include "ui/routine/routinehelp.h"
#include "ui/routine/routinepanes.h"
#include "ui/routine/routinescore.h"
#include "ui/routine/routinesession.h"
#include "ui/routine/routinetimer.h"
#include "ui/routine/statsfullview.h"
#include "ui/routine/todaypanel.h"
#include "ui/score/scoreview.h"
#include "ui/shell/actionregistry.h"
#include "ui/shell/commandpalette.h"
#include "ui/shell/keymap.h"
#include "ui/shell/panelframe.h"
#include "ui/shell/settings.h"
#include "ui/shell/shell.h"
#include "ui/theme/style.h"
#include "ui/theme/theme.h"

#include <catch2/catch_test_macros.hpp>

#include <QAbstractButton>
#include <QApplication>
#include <QDate>
#include <QDir>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenuBar>
#include <QMimeData>
#include <QMouseEvent>
#include <QPointer>
#include <QPrinter>
#include <QStatusBar>
#include <QTest>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <numbers>
#include <vector>

using namespace cc;
using namespace cc::ui;

namespace
{

QString fromView(std::string_view view)
{
    return QString::fromUtf8(view.data(), static_cast<qsizetype>(view.size()));
}

/// The copy workspace's score view; the routine strip has one of its own ("루틴 악보") since 2026-11-29.
ScoreView *copyScoreView(const Shell &shell)
{
    for (ScoreView *view : shell.findChildren<ScoreView *>()) {
        if (view->accessibleName() == QStringLiteral("악보")) {
            return view;
        }
    }
    return nullptr;
}

routine::RoutineState shellLoopState()
{
    routine::RoutineState state;
    state.moduleId = "02";
    state.modeId = "diatonic-loop";
    return state;
}

struct CollectingSink final : stats::IStatsSink {
    std::vector<stats::StatsEvent> events;

    void record(const stats::StatsEvent &event) override
    {
        events.push_back(event);
    }
    [[nodiscard]] cc::Result<void> clearAll() override
    {
        events.clear();
        return {};
    }
};

struct Fixture {
    std::filesystem::path userDir = std::filesystem::temp_directory_path() / "copycoach-tests" / "shell";
    AppPaths paths{std::filesystem::path(CC_DATA_DIR),
                   std::filesystem::path(CC_SOUND_DIR),
                   userDir,
                   std::filesystem::path(CC_VEROVIO_DATA_DIR)}; // the score engine's fonts live in the build tree
    Settings settings{userDir};
    Theme theme;
    ActionRegistry actions;
    Keymap keymap{userDir};
    RoutineSession session{routine::builtInRoutineDefinition(), shellLoopState()};

    Fixture()
    {
        std::filesystem::create_directories(userDir);
        REQUIRE(theme.load(paths.theme(true)));
        QApplication::setStyle(new CopyCoachStyle(theme)); // NOLINT(cppcoreguidelines-owning-memory) app owns it
    }
};

} // namespace

TEST_CASE("shell: builds from the registry and the docks are named by panel id")
{
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    QTest::qWait(50);

    REQUIRE(shell.menuBar()->actions().size()
            == 7); // 파일 모드 편집 보기 재생 설정 도움말 (루틴·카피 메뉴 삭제, user 2026-12-07)
    REQUIRE(shell.menuBar()->actions()[1]->text() == QStringLiteral("모드: 루틴(&M)")); // the title names the mode
    f.actions.action(action::Id::WorkspaceCopy)->trigger();
    REQUIRE(shell.menuBar()->actions()[1]->text() == QStringLiteral("모드: 카피(&M)"));
    f.actions.action(action::Id::WorkspaceRoutine)->trigger();
    REQUIRE(shell.minimumHeight() == 660);
    const auto docks = shell.findChildren<QDockWidget *>();
    // navigator, inspector, 오늘 할 것 (2026-12-06), stats, audio track, video, stem mixer, and the routine
    // centre's three panes (score, fretboard, keyboard; 2026-12-11)
    REQUIRE(docks.size() == 10);
    for (const QDockWidget *dock : docks) {
        bool known = false;
        for (const panel::Info &info : panel::infos) {
            known = known || dock->objectName() == fromView(info.id);
        }
        INFO(dock->objectName().toStdString());
        REQUIRE(known);
    }
    REQUIRE(f.actions.action(action::Id::WorkspaceRoutine)->isChecked());
    REQUIRE(f.actions.action(action::Id::RoutineChordNext)->isEnabled());
    REQUIRE_FALSE(f.actions.action(action::Id::CopySpeedDown)->isEnabled());
    REQUIRE_FALSE(
        f.actions.action(action::Id::TransportRecord)->isEnabled()); // not implemented yet: disabled, not hidden
    REQUIRE(f.actions.action(action::Id::FileNew)->isEnabled());
    REQUIRE(f.actions.action(action::Id::EditUndo)->isEnabled());
    // wired actions must not sit in the not-yet-implemented list (piece 9 and 10 regressions)
    REQUIRE(f.actions.action(action::Id::AppCommandPalette)->isEnabled());
    REQUIRE(f.actions.action(action::Id::AppKeymapEditor)->isEnabled());
    REQUIRE(f.actions.action(action::Id::AppPreferences)->isEnabled());
    REQUIRE(f.actions.action(action::Id::ViewDockStats)->isEnabled());
    REQUIRE(f.actions.action(action::Id::ViewStatsFull)->isEnabled()); // 연습 기록, 2026-11-29
    // no reader: the status bar still shows today's minutes, as zero (stats.md section 3)
    QLabel *today = nullptr;
    for (QLabel *label : shell.findChildren<QLabel *>()) {
        if (label->accessibleName() == QStringLiteral("오늘 연습 시간")) {
            today = label;
        }
    }
    REQUIRE(today != nullptr);
    REQUIRE(today->text() == QStringLiteral("오늘 0분"));
}

TEST_CASE("shell: a layout saved by an older dock arrangement is ignored, so the inspector lands right")
{
    Fixture f;
    AudioService audio(f.paths, f.settings);
    const auto inspectorArea = [](Shell &shell) {
        for (QDockWidget *dock : shell.findChildren<QDockWidget *>()) {
            if (dock->objectName() == fromView(panel::idOf(panel::Id::DockInspector))) {
                return shell.dockWidgetArea(dock);
            }
        }
        return Qt::NoDockWidgetArea;
    };
    {
        // a layout.json from an older arrangement (inspector left, 2026-12-06 morning), saved without a version
        Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
        shell.show();
        QTest::qWait(20);
        for (QDockWidget *dock : shell.findChildren<QDockWidget *>()) {
            if (dock->objectName() == fromView(panel::idOf(panel::Id::DockInspector))) {
                shell.addDockWidget(Qt::LeftDockWidgetArea, dock);
            }
        }
        REQUIRE(inspectorArea(shell) == Qt::LeftDockWidgetArea);
        f.settings.setLayoutState(workspace::Id::Routine, shell.saveState());
    }
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    QTest::qWait(20);
    REQUIRE(inspectorArea(shell) == Qt::RightDockWidgetArea);
    // a layout this version saved is restored as it was
    for (QDockWidget *dock : shell.findChildren<QDockWidget *>()) {
        if (dock->objectName() == fromView(panel::idOf(panel::Id::DockInspector))) {
            shell.addDockWidget(Qt::LeftDockWidgetArea, dock);
        }
    }
    shell.close();
    Shell again(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    again.show();
    QTest::qWait(20);
    REQUIRE(inspectorArea(again) == Qt::LeftDockWidgetArea);
}

TEST_CASE("shell: closing while the timer runs pauses it first, so the stop event carries the seconds")
{
    Fixture f;
    AudioService audio(f.paths, f.settings);
    CollectingSink sink;
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap, &sink});
    shell.show();
    QTest::qWait(50);
    f.actions.action(action::Id::RoutineTimerToggle)->trigger();
    REQUIRE(shell.timer()->timer().state() == routine::TimerState::Running);
    shell.timer()->advance(70);
    REQUIRE(sink.events.size() == 2); // the start and the first minute's tick
    REQUIRE(shell.close());
    REQUIRE(shell.timer()->timer().state() == routine::TimerState::Paused);
    REQUIRE(sink.events.size() == 3);
    REQUIRE(sink.events.back().type == stats::event::routineModuleStop);
    REQUIRE(sink.events.back().payload["elapsed"] == 70);
}

TEST_CASE("shell: a dock folds to a thin rail whose button unfolds it, and the view action still hides it")
{
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    QTest::qWait(50);
    f.actions.action(action::Id::WorkspaceCopy)->trigger(); // the routine's docks carry no caption (N 칠판)
    QTest::qWait(20);

    QDockWidget *inspector = nullptr;
    for (QDockWidget *dock : shell.findChildren<QDockWidget *>()) {
        if (dock->objectName() == fromView(panel::idOf(panel::Id::DockInspector))) {
            inspector = dock;
        }
    }
    REQUIRE(inspector != nullptr);
    REQUIRE(inspector->isVisible());
    const auto buttonNamed = [&](const QString &name) -> QToolButton * {
        for (QToolButton *button : inspector->findChildren<QToolButton *>()) {
            if (button->accessibleName() == name) {
                return button;
            }
        }
        return nullptr;
    };
    QToolButton *fold = buttonNamed(QStringLiteral("인스펙터 접기"));
    QToolButton *unfold = buttonNamed(QStringLiteral("인스펙터 펴기"));
    REQUIRE(fold != nullptr);
    REQUIRE(unfold != nullptr);
    REQUIRE_FALSE(fold->icon().isNull());
    REQUIRE_FALSE(unfold->icon().isNull());
    const int wide = inspector->width();
    fold->click();
    QTest::qWait(50);
    REQUIRE(inspector->isVisible()); // folded, not gone: the rail stays (user 2026-11-27 "펴는 버튼도 있어야지")
    REQUIRE(unfold->isVisible());
    REQUIRE(inspector->width() <= 2 * f.theme.spacing(theme::Spacing::TargetMin));
    unfold->click();
    QTest::qWait(50);
    REQUIRE(inspector->width() == wide);
    REQUIRE(fold->isVisible());
    f.actions.action(action::Id::ViewDockInspector)->trigger();
    QTest::qWait(20);
    REQUIRE(inspector->isHidden());
}

TEST_CASE("shell: the stopped scale already highlights the note the playhead points at")
{
    // User 2026-12-08: on first launch the scale should show the dashed form, not every note solid.
    Fixture f;
    f.session.setModule("01");
    f.session.setPlaybackStyle(routine::PlaybackStyle::Arp);
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.resize(1280, 720);
    shell.show();
    QTest::qWait(150); // the position poll runs and reports tick 0 even while stopped
    REQUIRE_FALSE(audio.isPlaying());
    auto *panel = shell.findChild<InstrumentPanel *>();
    REQUIRE(panel != nullptr);
    const auto dashed = [panel] {
        return std::ranges::any_of(panel->fretboard()->scene().dots, [](const FretDot &dot) {
            return dot.shape == DotShape::Dashed;
        });
    };
    for (int tries = 0; tries < 40 && !dashed(); ++tries) { // the first poll can come late in a full test run
        QTest::qWait(50);
    }
    REQUIRE(dashed()); // the note at the playhead (tick 0) is solid, the rest dashed, with no playback
}

TEST_CASE("shell: the Arp or Chord choice comes back as last set")
{
    // User 2026-12-08: the playback style reset to Chord every restart; now it persists like the view toggles.
    using setting::Key;
    Fixture f;
    f.settings.setValue(Key::ViewPlaybackStyle, nlohmann::json("arp")); // non-default (default chord)
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    REQUIRE(f.session.playbackStyle() == routine::PlaybackStyle::Arp); // restored at startup
    f.actions.action(action::Id::RoutinePlaybackStyle)->trigger(); // toggles to Chord
    REQUIRE(f.session.playbackStyle() == routine::PlaybackStyle::Chord);
    REQUIRE(f.settings.stringValue(Key::ViewPlaybackStyle) == QStringLiteral("chord")); // written straight back
}

TEST_CASE("shell: the countin and metronome toggles come back as last set")
{
    // User 2026-12-08: these transport toggles must persist across a restart, like the view toggles.
    using setting::Key;
    Fixture f;
    f.settings.setValue(Key::TransportCountIn, nlohmann::json(false)); // non-default (default true)
    f.settings.setValue(Key::TransportMetronome, nlohmann::json(true)); // non-default (default false)
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    REQUIRE_FALSE(f.actions.action(action::Id::TransportCountIn)->isChecked());
    REQUIRE(f.actions.action(action::Id::TransportMetronome)->isChecked());
    f.actions.action(action::Id::TransportMetronome)->toggle(); // a later change writes straight back to settings
    REQUIRE_FALSE(f.settings.boolValue(Key::TransportMetronome));
}

TEST_CASE("shell: the loop count button shows the stored count and writes a new one")
{
    // User 2026-12-08: the routine loop is a count (0 = ∞); the tray button carries it and persists a change.
    using setting::Key;
    Fixture f;
    f.settings.setValue(Key::TransportLoopCount, nlohmann::json(3)); // non-default (default 0 = ∞)
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    QToolButton *loop = nullptr;
    for (QToolButton *button : shell.findChildren<QToolButton *>()) {
        if (button->accessibleName() == QStringLiteral("루프 횟수")) {
            loop = button;
        }
    }
    REQUIRE(loop != nullptr);
    REQUIRE(loop->text().contains(QStringLiteral("3"))); // "루프 3×"
    loop->menu()->actions().first()->trigger(); // the ∞ item (count 0)
    REQUIRE(f.settings.intValue(Key::TransportLoopCount) == 0);
}

TEST_CASE("shell: switching module while playing stops at the new score's start")
{
    // User 2026-12-08: switching module mid-playback should stop, not keep playing, and rest the playhead at the
    // new score's start (before, the transport kept running past the new, shorter score and the playhead vanished).
    Fixture f;
    f.session.setModule("02");
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.resize(1280, 720);
    shell.show();
    QTest::qWait(60);
    f.actions.action(action::Id::TransportPlayPause)->trigger();
    QTest::qWait(250); // let the transport move into the loop
    REQUIRE(audio.isPlaying());
    f.session.setModule("01"); // the scale: a different length
    QTest::qWait(60);
    REQUIRE_FALSE(audio.isPlaying()); // stopped on the switch
    REQUIRE(audio.positionTicks() == 0); // rested at the new score's start, so the playhead is visible there
}

TEST_CASE("instrument panel: a custom per-degree colour overrides the role colour on the board")
{
    // User 2026-12-09: view.degree-colors lets the user set each scale degree's colour.
    Fixture f;
    f.session.setModule("01");
    const QColor custom(QStringLiteral("#ff00aa"));
    nlohmann::json colors = nlohmann::json::array();
    colors.push_back(custom.name().toStdString()); // degree 1 only; the rest keep their role colour
    f.settings.setValue(setting::Key::ViewDegreeColors, colors);
    InstrumentPanel panel(f.theme, f.settings, f.session);
    const auto &dots = panel.fretboard()->scene().dots;
    const bool hasCustom = std::ranges::any_of(dots, [&](const FretDot &dot) {
        return dot.fill == custom;
    });
    REQUIRE(hasCustom); // the degree-1 (root) notes carry the chosen colour
}

TEST_CASE("instrument panel: avoid notes are black and the characteristic note is a diamond when the view is on")
{
    // User 2026-12-08: a scale-practice overlay — avoid notes (black) and the mode's characteristic note (diamond).
    Fixture f;
    f.session.setModule("01");
    f.session.setOption("mode", "5"); // Mixolydian has both: the 4 is an avoid note, the b7 the characteristic
    f.session.setPlaybackStyle(routine::PlaybackStyle::Arp);
    f.settings.setValue(setting::Key::ViewAvoidNotes, nlohmann::json(true));
    InstrumentPanel panel(f.theme, f.settings, f.session);
    const auto &dots = panel.fretboard()->scene().dots;
    // Mixolydian: the 4 is an avoid note (black), the b7 is the characteristic note (a diamond).
    const bool hasBlack = std::ranges::any_of(dots, [](const FretDot &dot) {
        return dot.fill == QColor(Qt::black);
    });
    const bool hasDiamond = std::ranges::any_of(dots, [](const FretDot &dot) {
        return dot.shape == DotShape::Diamond;
    });
    REQUIRE(hasBlack);
    REQUIRE(hasDiamond);
    // off by default: no black, no diamonds in the scale
    f.settings.setValue(setting::Key::ViewAvoidNotes, nlohmann::json(false));
    const auto &plain = panel.fretboard()->scene().dots;
    REQUIRE(std::ranges::none_of(plain, [](const FretDot &dot) {
        return dot.fill == QColor(Qt::black) || dot.shape == DotShape::Diamond;
    }));
}

TEST_CASE("instrument panel: the keyboard mirrors the fretboard's highlighting")
{
    // User 2026-12-08: the keyboard follows playback like the fretboard.
    Fixture f;
    // a chord module shows the next voicing as dashed preview keys
    InstrumentPanel loopPanel(f.theme, f.settings, f.session);
    f.session.setSelectedSlot(0);
    const auto &loopMarks = loopPanel.keyboard()->marks();
    const bool anyDashed = std::ranges::any_of(loopMarks, [](const KeyMark &m) {
        return m.shape == DotShape::Dashed || m.shape == DotShape::DashedDiamond;
    });
    REQUIRE(anyDashed); // the next chord's preview keys
    // the scale lights the note playing now, dashes the rest
    f.session.setModule("01");
    f.session.setPlaybackStyle(routine::PlaybackStyle::Arp);
    InstrumentPanel scalePanel(f.theme, f.settings, f.session);
    REQUIRE(std::ranges::none_of(scalePanel.keyboard()->marks(), [](const KeyMark &m) {
        return m.shape == DotShape::Dashed;
    })); // stopped: all solid
    f.session.setPlayingTick(0);
    const auto &marks = scalePanel.keyboard()->marks();
    const auto playing = f.session.playingScalePosition();
    REQUIRE(playing.has_value());
    const theory::Midi lit = f.session.tuning().pitchAt(*playing);
    int solid = 0;
    for (const KeyMark &m : marks) {
        if (m.pitch == lit) {
            REQUIRE(m.shape == DotShape::Circle);
            ++solid;
        } else {
            REQUIRE(m.shape == DotShape::Dashed);
        }
    }
    REQUIRE(solid >= 1);
    f.session.setPlayingTick(std::nullopt);
    REQUIRE(std::ranges::none_of(scalePanel.keyboard()->marks(), [](const KeyMark &m) {
        return m.shape == DotShape::Dashed;
    }));
}

TEST_CASE("instrument panel: the scale lights the note playing now and dashes the rest")
{
    // User 2026-12-07: in the scale, the notes other than the one being played show like the triad's next dots.
    Fixture f;
    f.session.setModule("01");
    f.session.setPlaybackStyle(routine::PlaybackStyle::Arp);
    InstrumentPanel panel(f.theme, f.settings, f.session);
    const std::vector<Slot> &runList = f.session.slotList();
    REQUIRE(runList.size() == 1);
    REQUIRE(runList.front().isScaleRun);
    const int total = static_cast<int>(panel.fretboard()->scene().dots.size());
    REQUIRE(total > 2);
    // stopped: every dot solid (a circle), nothing dashed
    REQUIRE(std::ranges::none_of(panel.fretboard()->scene().dots, [](const FretDot &dot) {
        return dot.shape == DotShape::Dashed;
    }));
    // playing: the note at the current beat is solid, the rest dashed
    f.session.setPlayingTick(0); // the first beat: the lowest form note
    const auto playing = f.session.playingScalePosition();
    REQUIRE(playing.has_value());
    int solid = 0;
    int dashed = 0;
    for (const FretDot &dot : panel.fretboard()->scene().dots) {
        if (dot.position == *playing) {
            REQUIRE(dot.shape == DotShape::Circle);
            ++solid;
        } else {
            REQUIRE(dot.shape == DotShape::Dashed);
            ++dashed;
        }
    }
    REQUIRE(solid == 1);
    REQUIRE(dashed == total - 1);
    // a later beat lights a different note
    const model::Tick beat = model::durationTicks(model::beatDur(f.session.state().timeSig));
    f.session.setPlayingTick(beat);
    REQUIRE(f.session.playingScalePosition() != playing);
    // stopped again: all solid
    f.session.setPlayingTick(std::nullopt);
    REQUIRE_FALSE(f.session.playingScalePosition().has_value());
    REQUIRE(std::ranges::none_of(panel.fretboard()->scene().dots, [](const FretDot &dot) {
        return dot.shape == DotShape::Dashed;
    }));
}

TEST_CASE("instrument panel: a position the next slot keeps rings the current dot instead of hiding a dashed one")
{
    // User 2026-11-27: when the next voicing shared a position with the current one, only the current dot showed.
    Fixture f;
    InstrumentPanel panel(f.theme, f.settings, f.session);
    int rings = 0;
    int shared = 0;
    const std::vector<Slot> &slotList = f.session.slotList();
    const int count = static_cast<int>(slotList.size());
    for (int i = 0; i < count; ++i) {
        f.session.setSelectedSlot(i);
        const Slot &next = slotList[static_cast<std::size_t>((i + 1) % count)];
        for (const SlotNote &note : next.notes) {
            const bool current =
                std::ranges::any_of(slotList[static_cast<std::size_t>(i)].notes, [&](const SlotNote &n) {
                    return n.position == note.position;
                });
            shared += (note.kind != DotKind::Upper && current) ? 1 : 0;
        }
        const FretboardScene &scene = panel.fretboard()->scene();
        for (const FretDot &dot : scene.dots) {
            REQUIRE(std::ranges::count(scene.dots, dot.position, &FretDot::position) == 1); // nothing hides a dot
            rings += dot.nextToo ? 1 : 0;
        }
    }
    INFO("shared positions across the loop: " << shared);
    REQUIRE(rings == shared);
    // the ring carries the next chord's degree when it differs; with note names nothing differs
    f.session.setSelectedSlot(0);
    const auto labelled = [&] {
        return std::ranges::count_if(panel.fretboard()->scene().dots, [](const FretDot &dot) {
            return !dot.nextLabel.isEmpty();
        });
    };
    f.settings.setValue(setting::Key::ViewFretboardLabel, nlohmann::json("degree"));
    const auto degreeLabels = labelled();
    f.settings.setValue(setting::Key::ViewFretboardLabel, nlohmann::json("name"));
    REQUIRE(labelled() == 0);
    for (const FretDot &dot : panel.fretboard()->scene().dots) {
        REQUIRE(dot.nextLabel.isEmpty());
    }
    INFO("degree labels on rings at slot 1: " << degreeLabels);
    REQUIRE(degreeLabels >= 0);
    // the next chord's preview dots carry its chord colour (user 2026-11-29: one grey ring for every chord was
    // invisible); the upper four are named by the score balloon since 2026-12-06 (routinescore_test)
    f.session.setOption("upper", "on");
    f.settings.setValue(setting::Key::ViewFretboardRoot, nlohmann::json("hide"));
    const Slot &nextSlot = slotList[1];
    for (const FretDot &dot : panel.fretboard()->scene().dots) {
        if (dot.shape == DotShape::Dashed || dot.shape == DotShape::DashedDiamond) {
            REQUIRE(dot.fill == f.theme.onBoard(nextSlot.chordColor, true));
        }
        if (dot.nextToo) {
            REQUIRE(dot.nextFill == f.theme.onBoard(nextSlot.chordColor, true));
        }
    }
    f.settings.setValue(setting::Key::ViewFretboardRoot, nlohmann::json("show"));
    f.session.setOption("upper", "off");
}

TEST_CASE("shell: every inspector segment keeps its own checked button")
{
    // User 2026-11-27: in module 03 only one of cycle / direction / inversion / strings showed as selected.
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    QTest::qWait(50);
    f.session.setModule("03");
    QTest::qWait(20);
    const auto button = [&](const QString &name) -> QToolButton * {
        for (QToolButton *b : shell.findChildren<QToolButton *>()) {
            if (b->accessibleName() == name) {
                return b;
            }
        }
        return nullptr;
    };
    REQUIRE(button(QStringLiteral("3·6")) != nullptr);
    button(QStringLiteral("3·6"))->click();
    QTest::qWait(20);
    REQUIRE(f.session.state().options.at("cycle") == "3-6");
    REQUIRE(button(QStringLiteral("3·6"))->isChecked());
    REQUIRE(button(QStringLiteral("상행"))->isChecked());
    REQUIRE(button(QStringLiteral("자동"))->isChecked());
    REQUIRE(button(QStringLiteral("123"))->isChecked());
    REQUIRE_FALSE(button(QStringLiteral("2·7"))->isChecked());
}

TEST_CASE("shell: the module line sits above the fretboard and the mode line above the options")
{
    // User 2026-11-28: the module texts were nowhere to be seen (the mode line had taken the fretboard slot).
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    QTest::qWait(50);
    f.session.setModule("02");
    QTest::qWait(20);
    // the head row over the board names the current module alone (user 2026-12-06 "현재 진행중인 항목만")
    auto *head = shell.findChild<ModuleHead *>();
    REQUIRE(head != nullptr);
    // the one line that says module · key mode (user 2026-12-06 evening: out of the inspector, no number)
    REQUIRE(head->moduleText()
            == QStringLiteral("쉘 + 드롭 2 · %1 다이어토닉 루프").arg(keyLabel(f.session.state().currentKey)));
    REQUIRE(head->timeText() == QStringLiteral("00:00 / 10:00"));
    // the module's text is behind the "?" right of its name in 오늘 할 것; no sentence on screen (user 2026-12-06)
    auto *today = shell.findChild<TodayPanel *>();
    REQUIRE(today != nullptr);
    REQUIRE(today->helpButton(1)->property("helpTopic").toString() == QStringLiteral("02"));
    REQUIRE(today->helpButton(1)->property("helpText").toString() == moduleHelp("02"));
    QToolButton *modeHelpButton = nullptr; // the mode's line moved to the inspector's 모드 title (흐름 2)
    for (QToolButton *b : shell.findChildren<QToolButton *>()) {
        modeHelpButton = b->accessibleName() == QStringLiteral("모드 도움말") ? b : modeHelpButton;
    }
    REQUIRE(modeHelpButton != nullptr);
    REQUIRE(modeHelpButton->property("helpText").toString() == modeHelp("diatonic-loop"));
    // the "?" opens the help overlay on its topic (user 2026-12-07); another "?" changes the topic in place
    today->helpButton(1)->click();
    auto *help = shell.findChild<HelpOverlay *>();
    REQUIRE(help != nullptr);
    REQUIRE(help->topicId() == "02");
    REQUIRE(help->exampleSlots().size() == 2); // Dm7 → G7, one diagram each
    REQUIRE(help->diagrams().size() == 2);
    modeHelpButton->click();
    REQUIRE(help->topicId() == "diatonic-loop");
    REQUIRE(shell.findChildren<HelpOverlay *>().size() == 1);
    help->boardButton()->click(); // the example onto the central board: the session follows it
    REQUIRE(f.session.state().moduleId == "02");
    REQUIRE(f.session.state().modeId == "diatonic-loop");
    help->hide();
    // Left / Right walk the chords too (user 2026-11-28), next to the PgUp / PgDown they had.
    REQUIRE(f.actions.action(action::Id::RoutineChordNext)->shortcuts().contains(QKeySequence(Qt::Key_Right)));
    REQUIRE(f.actions.action(action::Id::RoutineChordPrev)->shortcuts().contains(QKeySequence(Qt::Key_Left)));
}

TEST_CASE("shell: the today rows and the mode buttons follow the session and drive it")
{
    // User 2026-11-28 (option C): no navigator dock; the module is chosen in the 오늘 할 것 dock since 2026-12-06.
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    QTest::qWait(50);
    auto *modules = shell.findChild<TodayPanel *>();
    REQUIRE(modules != nullptr);
    // 04 라인 left 2026-12-05; "05" rudiment 2026-12-10; "06" lick 2026-12-11; "07" rhythm 2026-12-15
    REQUIRE(TodayPanel::moduleCount == 6);
    const auto modeButton = [&](const QString &name) -> QToolButton * {
        for (QToolButton *b : shell.findChildren<QToolButton *>()) {
            if (b->accessibleName() == name) {
                return b;
            }
        }
        return nullptr;
    };
    f.session.setModule("02");
    f.session.setMode("secondary-dominant");
    QTest::qWait(20);
    REQUIRE(modules->nameButton(1)->font().bold());
    REQUIRE(modeButton(QStringLiteral("세컨더리 도미넌트"))->isChecked());
    REQUIRE_FALSE(modeButton(QStringLiteral("다이어토닉 루프"))->isChecked());
    // A click must not rebuild the segment it sits in: the pill slides there (user 2026-12-03). Only a new module
    // rebuilds the modes and only a new mode rebuilds the steps.
    const QPointer<QToolButton> scale = modeButton(QStringLiteral("크로매틱")); // 어퍼 스트럭처, a step of this mode
    scale->click();
    QTest::qWait(20);
    REQUIRE(f.session.state().options.at("upper") == "chromatic");
    REQUIRE_FALSE(scale.isNull());
    REQUIRE(scale->isChecked());
    const QPointer<QToolButton> diatonic = modeButton(QStringLiteral("다이어토닉 루프"));
    diatonic->click();
    QTest::qWait(20);
    REQUIRE_FALSE(diatonic.isNull());
    REQUIRE(diatonic->isChecked());
    REQUIRE(scale.isNull()); // a new mode brings new steps
    modules->nameButton(2)->click(); // a click on the module's name in 오늘 할 것
    REQUIRE(f.session.state().moduleId == "03");
    REQUIRE(f.session.state().modeId == "closed");
    REQUIRE(diatonic.isNull()); // a new module brings new modes
    modeButton(QStringLiteral("오픈"))->click();
    REQUIRE(f.session.state().modeId == "open");
    REQUIRE(modeButton(QStringLiteral("다이어토닉 루프")) == nullptr); // only the current module's modes exist
    modules->nameButton(0)->click(); // the scale's 운지 패턴: 대각선 · 수직 · 수평 (user 2026-12-07)
    QTest::qWait(20);
    REQUIRE(modeButton(QStringLiteral("대각선"))->isVisible());
    REQUIRE(modeButton(QStringLiteral("수직")) != nullptr);
    REQUIRE(modeButton(QStringLiteral("수평")) != nullptr);
    REQUIRE(f.session.state().modeId == "diagonal"); // the routine's own form stays the default
}

TEST_CASE("shell: today's routine heads the inspector and offers the plan back only when strayed")
{
    // User 2026-11-28: "다시 배정" meant nothing; now the button appears only when keys or mode differ from today's.
    // Since 2026-12-06 the title and the day's two keys head the inspector (the chalkboard's left column).
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    QTest::qWait(50);
    const int qtDay = QDate::currentDate().dayOfWeek();
    const theory::WeekdayPlan &plan = f.session.definition().weekdayPlan[static_cast<std::size_t>(qtDay % 7)];
    f.actions.action(action::Id::RoutineTodayReassign)->trigger();
    QTest::qWait(20);
    REQUIRE(f.session.state().keys.size() == 2);
    REQUIRE(f.session.state().day == RoutineSession::localDay());
    // the plan-back button left the inspector with 오늘 조정 (user 2026-12-06); the action still does it
    f.session.setKeys({static_cast<theory::PitchClass>((plan.keys[0] + 1) % 12)});
    QTest::qWait(20);
    REQUIRE(f.session.state().keys.size() == 1);
    f.actions.action(action::Id::RoutineTodayReassign)->trigger();
    QTest::qWait(20);
    REQUIRE(f.session.state().keys.size() == 2);
    // the [조정] button in 오늘 할 것 carries routine.today.adjust
    QToolButton *adjust = nullptr;
    for (QToolButton *b : shell.findChildren<QToolButton *>()) {
        adjust = b->accessibleName() == QStringLiteral("루틴 편집") ? b : adjust;
    }
    REQUIRE(adjust != nullptr);
    REQUIRE(adjust->defaultAction() == f.actions.action(action::Id::RoutineTodayAdjust));
    // the practice timer is the module head's time now (user 2026-12-07): "00:00 / 10:00", a click starts / pauses
    QToolButton *timerButton = nullptr;
    for (QToolButton *b : shell.findChildren<QToolButton *>()) {
        timerButton = b->accessibleName() == QStringLiteral("연습 시작/멈춤") ? b : timerButton;
    }
    REQUIRE(timerButton != nullptr);
    REQUIRE(timerButton->text() == QStringLiteral("00:00 / 10:00"));
    REQUIRE(timerButton->toolTip() == QStringLiteral("연습 시작"));
    timerButton->click();
    REQUIRE(shell.timer()->timer().state() == routine::TimerState::Running);
    REQUIRE(timerButton->toolTip() == QStringLiteral("연습 멈춤"));
    // Arp / Chord: the inspector's 재생 group since 2026-12-06 (request 1)
    QToolButton *chord = nullptr;
    for (QToolButton *b : shell.findChildren<QToolButton *>()) {
        chord = b->accessibleName() == QStringLiteral("재생 방식 Chord") ? b : chord;
    }
    REQUIRE(chord != nullptr);
    chord->click();
    REQUIRE(f.session.playbackStyle() == routine::PlaybackStyle::Chord);
    // 음표 / 타브 / 숨기기 (user 2026-11-29, 2026-12-05 request 2): one choice over view.routine-staff and
    // view.score-strip; the strip follows, the action flips the staff
    QToolButton *tab = nullptr;
    QToolButton *hidden = nullptr;
    QToolButton *notation = nullptr;
    for (QToolButton *b : shell.findChildren<QToolButton *>()) {
        tab = b->accessibleName() == QStringLiteral("악보 TAB") ? b : tab;
        hidden = b->accessibleName() == QStringLiteral("악보 끔") ? b : hidden;
        notation = b->accessibleName() == QStringLiteral("악보 오선보") ? b : notation;
    }
    REQUIRE(tab != nullptr);
    REQUIRE(hidden != nullptr);
    auto *strip = shell.findChild<RoutineScoreStrip *>();
    REQUIRE(strip != nullptr);
    REQUIRE_FALSE(strip->tabShown());
    REQUIRE(notation->isChecked());
    tab->click();
    REQUIRE(f.settings.stringValue(setting::Key::ViewRoutineStaff) == QStringLiteral("tab"));
    REQUIRE(strip->tabShown());
    f.actions.action(action::Id::RoutineScoreStaff)->trigger(); // notation -> TAB -> both -> notation
    REQUIRE(f.settings.stringValue(setting::Key::ViewRoutineStaff) == QStringLiteral("both"));
    REQUIRE_FALSE(strip->tabShown());
    REQUIRE_FALSE(tab->isChecked());
    f.actions.action(action::Id::RoutineScoreStaff)->trigger();
    REQUIRE(f.settings.stringValue(setting::Key::ViewRoutineStaff) == QStringLiteral("notation"));
    REQUIRE(notation->isChecked());
    hidden->click();
    REQUIRE_FALSE(f.settings.boolValue(setting::Key::ViewScoreStrip));
    REQUIRE(hidden->isChecked());
    notation->click();
    REQUIRE(f.settings.boolValue(setting::Key::ViewScoreStrip));
    REQUIRE_FALSE(strip->tabShown());
    // the toolbar belongs to the copy workspace; the chalkboard has none (N 칠판 2026-12-06)
    REQUIRE(shell.findChild<QToolBar *>()->isHidden());
    f.actions.action(action::Id::WorkspaceCopy)->trigger();
    QTest::qWait(20);
    REQUIRE_FALSE(shell.findChild<QToolBar *>()->isHidden());
}

TEST_CASE(
    "instrument panel: the whole view adds every other voicing faintly with its name, the current view "
    "shows the slot alone")
{
    // User 2026-11-29 (mockup C, the original app's screens): the whole progression on one board. The switch
    // is the inspector's 보기 › 지판 row since 2026-12-06.
    Fixture f;
    InstrumentPanel panel(f.theme, f.settings, f.session);
    const InspectorPanel inspector(f.theme, f.settings, f.session);
    f.session.setSelectedSlot(0);
    const auto faint = [&] {
        return std::ranges::count_if(panel.fretboard()->scene().dots, &FretDot::faint);
    };
    REQUIRE(faint() == 0);
    REQUIRE(panel.fretboard()->scene().names.empty());
    QToolButton *whole = nullptr;
    QToolButton *current = nullptr;
    for (QToolButton *b : inspector.findChildren<QToolButton *>()) {
        whole = b->accessibleName() == QStringLiteral("지판 전체 진행") ? b : whole;
        current = b->accessibleName() == QStringLiteral("지판 현재 코드") ? b : current;
    }
    REQUIRE(whole != nullptr);
    REQUIRE(current != nullptr);
    REQUIRE(current->isChecked());
    whole->click();
    REQUIRE(f.settings.boolValue(setting::Key::ViewFretboardWhole));
    const FretboardScene &scene = panel.fretboard()->scene();
    const std::vector<Slot> &slotList = f.session.slotList();
    REQUIRE(faint() > 0);
    REQUIRE(scene.names.size() == slotList.size());
    REQUIRE(std::ranges::count_if(scene.names, &FretName::bold) == 1);
    REQUIRE(scene.names.front().text == slotList.front().name);
    REQUIRE_FALSE(scene.lines.empty());
    for (const FretDot &dot : scene.dots) { // the shown slot's own dots stay solid
        const bool own = std::ranges::any_of(slotList.front().notes, [&](const SlotNote &n) {
            return n.position == dot.position;
        });
        if (dot.shape == DotShape::Circle || dot.shape == DotShape::Diamond) {
            REQUIRE((own || dot.faint));
        }
    }
    current->click(); // (the routine.board.whole action is wired by the shell, not the bare panel)
    REQUIRE_FALSE(f.settings.boolValue(setting::Key::ViewFretboardWhole));
    REQUIRE(faint() == 0);
    REQUIRE(current->isChecked());
}

TEST_CASE("shell: the drop 2 switch sets root hidden + upper on and follows either one")
{
    // User 2026-11-27: drop 2 had no button of its own; it belongs in the inspector.
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    QTest::qWait(50);
    const auto button = [&](const QString &name) -> QToolButton * {
        for (QToolButton *b : shell.findChildren<QToolButton *>()) {
            if (b->accessibleName() == name) {
                return b;
            }
        }
        return nullptr;
    };
    f.session.setModule("01");
    QTest::qWait(20);
    REQUIRE(button(QStringLiteral("드롭 2 켬")) == nullptr); // module 02 only
    f.session.setModule("02");
    QTest::qWait(20);
    REQUIRE(button(QStringLiteral("드롭 2 끔"))->isChecked());
    button(QStringLiteral("드롭 2 켬"))->click();
    QTest::qWait(20);
    REQUIRE(f.session.state().options.at("upper") == "on");
    REQUIRE(f.settings.stringValue(setting::Key::ViewFretboardRoot) == QStringLiteral("hide"));
    REQUIRE(button(QStringLiteral("드롭 2 켬"))->isChecked());
    f.settings.setValue(setting::Key::ViewFretboardRoot, nlohmann::json("show")); // one half changed by hand
    QTest::qWait(20);
    REQUIRE(button(QStringLiteral("드롭 2 끔"))->isChecked());
    REQUIRE(f.session.state().options.at("upper") == "on"); // the switch only reads; it does not undo
    button(QStringLiteral("드롭 2 끔"))->click();
    QTest::qWait(20);
    REQUIRE(f.session.state().options.at("upper") == "off");
}

TEST_CASE("shell: resuming after a pause shows the playing chord again")
{
    // User 2026-11-27 "일시정지 → 재생 → 제대로 된 위치에서 시작하지 않음": the engine only announced a slot when
    // it changed, and the UI had dropped it on pause, so the resumed chord stayed unmarked until the next one.
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    QTest::qWait(50);
    f.actions.action(action::Id::TransportCountIn)->setChecked(false);
    QAction *play = f.actions.action(action::Id::TransportPlayPause);
    play->trigger();
    QTest::qWait(300);
    REQUIRE(f.session.playingSlot() == 0);
    play->trigger(); // pause
    QTest::qWait(150);
    REQUIRE(f.session.playingSlot() == -1);
    play->trigger(); // resume
    QTest::qWait(300);
    REQUIRE(f.session.playingSlot() == 0);
    // Resume replays the note that was sounding from its start (user 2026-12-08), so it stays in the first
    // measure and does not jump to a bar; the chord is marked again (the 2026-11-27 fix).
    REQUIRE(audio.positionTicks() < 4 * theory::ticksPerQuarter);
    play->trigger();
    QTest::qWait(150);
}

TEST_CASE("shell: play starts at the selected chord, stop goes to bar one, Ctrl+Space plays from there")
{
    // User 2026-11-27: play used to resume wherever the engine was; the selected chord is the playhead now.
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    QTest::qWait(50);
    f.session.setSelectedSlot(3);
    QTest::qWait(60);
    REQUIRE(audio.positionTicks() == std::int64_t{3} * 4 * theory::ticksPerQuarter); // 4/4, one bar per slot
    f.actions.action(action::Id::TransportStop)->trigger();
    QTest::qWait(60);
    REQUIRE_FALSE(audio.isPlaying());
    REQUIRE(audio.positionTicks() == 0);
    REQUIRE(f.session.selectedSlot() == 0);
    f.session.setSelectedSlot(2);
    f.actions.action(action::Id::TransportPlayFromStart)->trigger();
    QTest::qWait(120);
    REQUIRE(audio.isPlaying());
    REQUIRE(f.session.selectedSlot() == 0);
    REQUIRE(f.actions.action(action::Id::TransportPlayPause)->iconText() == QStringLiteral("일시정지"));
    f.actions.action(action::Id::TransportStop)->trigger();
    QTest::qWait(120);
    REQUIRE_FALSE(audio.isPlaying());
    REQUIRE(f.actions.action(action::Id::TransportPlayPause)->iconText() == QStringLiteral("재생"));
}

TEST_CASE("shell: workspace switch, panel maximize and routine actions")
{
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    QTest::qWait(50);

    f.actions.action(action::Id::WorkspaceCopy)->trigger();
    REQUIRE(shell.activeWorkspace() == workspace::Id::Copy);
    REQUIRE(f.actions.action(action::Id::CopySpeedDown)->isEnabled());
    REQUIRE_FALSE(f.actions.action(action::Id::RoutineChordNext)->isEnabled());
    f.actions.action(action::Id::WorkspaceRoutine)->trigger();
    REQUIRE(shell.activeWorkspace() == workspace::Id::Routine);

    // 연습 기록 (view.stats-full, user 2026-11-29 "팝업으로"): a modeless window made on first use, Esc closes it.
    REQUIRE_FALSE(f.actions.action(action::Id::ViewStatsFull)->isCheckable());
    REQUIRE(shell.findChild<StatsFullView *>() == nullptr);
    f.actions.action(action::Id::ViewStatsFull)->trigger();
    QTest::qWait(20);
    auto *statsFull = shell.findChild<StatsFullView *>();
    REQUIRE(statsFull != nullptr);
    REQUIRE(statsFull->isVisible());
    REQUIRE(statsFull->window() != &shell);
    REQUIRE(statsFull->window()->windowTitle() == QStringLiteral("통계"));
    QTest::keyClick(statsFull->window(), Qt::Key_Escape);
    QTest::qWait(20);
    REQUIRE_FALSE(statsFull->isVisible());
    REQUIRE(shell.activeWorkspace() == workspace::Id::Routine);

    // 악보 줄 켬/끔 (view.score-strip, user 2026-12-02): the head and the strip go together
    const auto *scoreStrip = shell.findChild<RoutineScoreStrip *>();
    REQUIRE(scoreStrip->isVisibleTo(&shell));
    f.actions.action(action::Id::InstrumentScoreStrip)->trigger();
    REQUIRE_FALSE(f.settings.boolValue(setting::Key::ViewScoreStrip));
    REQUIRE_FALSE(scoreStrip->isVisibleTo(&shell));
    f.actions.action(action::Id::InstrumentScoreStrip)->trigger();
    REQUIRE(scoreStrip->isVisibleTo(&shell));

    REQUIRE(f.session.selectedSlot() == 0);
    f.actions.action(action::Id::RoutineChordNext)->trigger();
    REQUIRE(f.session.selectedSlot() == 1);
    f.actions.action(action::Id::RoutineChordSelectN, 5)->trigger();
    REQUIRE(f.session.selectedSlot() == 4);
    f.actions.action(action::Id::RoutineTempoUp5)->trigger();
    REQUIRE(f.session.state().tempoBpm == 65.0);
    f.actions.action(action::Id::RoutineModuleN, 3)->trigger();
    REQUIRE(f.session.state().moduleId == "03");
    f.actions.action(action::Id::FretboardLabel)->trigger();
    REQUIRE(f.settings.stringValue(setting::Key::ViewFretboardLabel) == QStringLiteral("name"));
    f.actions.action(action::Id::RoutineTimerToggle)->trigger();
    REQUIRE(shell.timer()->timer().state() == routine::TimerState::Running);
    REQUIRE(shell.timer()->currentModule() == 2); // module 03 entered above
    REQUIRE(shell.timer()->timer().lengthSeconds() == 600);
    shell.timer()->advance(600);
    REQUIRE(shell.timer()->timer().state() == routine::TimerState::Finished);
    f.actions.action(action::Id::RoutineTimerReset)->trigger();
    REQUIRE(shell.timer()->timer().state() == routine::TimerState::Idle);
    REQUIRE(shell.timer()->timer().elapsedSeconds(2) == 600);
    f.actions.action(action::Id::TransportPlayPause)->trigger();
    QTest::qWait(120);
    REQUIRE(audio.isPlaying());
    f.actions.action(action::Id::TransportPanic)->trigger();
    QTest::qWait(120);
    REQUIRE_FALSE(audio.isPlaying());
}

TEST_CASE("shell: renders dark and light screenshots into the build folder")
{
    // Not an assertion about pixels: the images under <build>/shots/ are for eyes (mockup M2 comparison).
    for (const bool dark : {true, false}) {
        Fixture f;
        REQUIRE(f.theme.load(f.paths.theme(dark)));
        QApplication::setPalette(f.theme.palette(Surface::Canvas));
        AudioService audio(f.paths, f.settings);
        Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
        f.session.setOption("upper", "on");
        f.settings.setValue(setting::Key::ViewKeyboardStrip, nlohmann::json(true)); // the keyboard is in the picture
        shell.resize(1280, 720);
        shell.show();
        QTest::qWait(100);
        const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
        REQUIRE(shots.mkpath(QStringLiteral(".")));
        const QString file =
            shots.filePath(dark ? QStringLiteral("shell-dark.png") : QStringLiteral("shell-light.png"));
        REQUIRE(shell.grab().save(file));
    }
}

// User 2026-12-06 "다크 테마 글씨가 안보여": labels and rules coloured from a token at construction kept the
// light ink after 보기 › 다크 테마 at runtime. Every widget bound through bindInk follows the switch; the shot
// shell-switched-dark.png is the board after the switch, for eyes.
TEST_CASE("shell: switching the theme at runtime recolours every bound label and rule")
{
    Fixture f;
    REQUIRE(f.theme.load(f.paths.theme(false)));
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    f.settings.setValue(setting::Key::ViewKeyboardStrip, nlohmann::json(true));
    shell.resize(1280, 720);
    shell.show();
    QTest::qWait(100);
    const auto boundWidgets = [&shell] {
        QList<QWidget *> bound;
        for (QWidget *widget : shell.findChildren<QWidget *>()) {
            if (widget->property("inkBound").toBool()) {
                bound.push_back(widget);
            }
        }
        return bound;
    };
    const auto colourOf = [](const QWidget *widget) {
        return widget->palette().color(static_cast<QPalette::ColorRole>(widget->property("inkRole").toInt()));
    };
    const auto tokenOf = [](const QWidget *widget) {
        return static_cast<theme::Token>(widget->property("inkToken").toInt());
    };
    REQUIRE(boundWidgets().size() > 20); // today rows, inspector row labels, rules, the head line
    const QColor lightSecondary = f.theme.color(theme::Token::ContentColorSecondary);

    REQUIRE(f.theme.load(f.paths.theme(true)));
    QTest::qWait(50);
    REQUIRE(f.theme.color(theme::Token::ContentColorSecondary) != lightSecondary);
    for (const QWidget *widget : boundWidgets()) {
        INFO(widget->metaObject()->className() << " " << widget->objectName().toStdString());
        CHECK(colourOf(widget) == f.theme.color(tokenOf(widget)));
    }
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    REQUIRE(shell.grab().save(shots.filePath(QStringLiteral("shell-switched-dark.png"))));
}

// User 2026-12-03 "타브로 했을 때 아래가 잘리는데": at the hard minimum window the whole strip stays on screen,
// TAB and notation, Chord and Arp, with the keyboard shown. Shots land in <build>/shots/.
TEST_CASE("shell: the score strip's bottom stays on screen at the minimum window in every staff and style")
{
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    f.settings.setValue(setting::Key::ViewKeyboardStrip, nlohmann::json(true));
    shell.resize(1280, 660);
    shell.show();
    QTest::qWait(100);
    const auto *strip = shell.findChild<RoutineScoreStrip *>();
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    for (const auto style : {routine::PlaybackStyle::Chord, routine::PlaybackStyle::Arp}) {
        f.session.setPlaybackStyle(style);
        for (const char *staff : {"notation", "tab"}) {
            f.settings.setValue(setting::Key::ViewRoutineStaff, QString::fromLatin1(staff));
            QTest::qWait(60);
            const QRect inShell(strip->mapTo(&shell, QPoint(0, 0)), strip->size());
            INFO("style " << static_cast<int>(style) << " staff " << staff << " strip " << inShell.top() << ".."
                          << inShell.bottom() << " of shell " << shell.height());
            CHECK(strip->view()->document().pageCount() == 1);
            CHECK(inShell.bottom()
                  < shell.centralWidget()->mapTo(&shell, QPoint(0, 0)).y() + shell.centralWidget()->height());
            const QString name = QStringLiteral("shell-660-%1-%2.png")
                                     .arg(style == routine::PlaybackStyle::Arp ? "arp" : "chord")
                                     .arg(QString::fromLatin1(staff));
            REQUIRE(shell.grab().save(shots.filePath(name)));
        }
    }
}

TEST_CASE("shell: key prediction offers the key and cents inline and accept writes both as edits")
{
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    // four seconds of a D major triad with harmonics, A4 = 440 Hz
    const std::filesystem::path wav = f.userDir / "dmajor.wav";
    {
        constexpr int rate = 44100;
        std::vector<float> stereo(static_cast<std::size_t>(rate) * 4 * 2, 0.0F);
        for (std::size_t i = 0; i < stereo.size() / 2; ++i) {
            const double t = static_cast<double>(i) / rate;
            double v = 0.0;
            for (const int midi : {50, 54, 57, 62}) { // D F# A d
                const double f0 = 440.0 * std::pow(2.0, (midi - 69) / 12.0);
                for (int h = 1; h <= 3; ++h) {
                    v += std::sin(2.0 * std::numbers::pi * f0 * h * t) / (h * h);
                }
            }
            stereo[i * 2] = static_cast<float>(0.1 * v);
            stereo[(i * 2) + 1] = stereo[i * 2];
        }
        media::AudioFileWriter writer;
        REQUIRE(writer.open(wav, rate, 2, media::AudioFileFormat::WavFloat));
        REQUIRE(writer.write(stereo));
        REQUIRE(writer.close());
    }
    const QString scoreFile = QString::fromStdWString(
        (std::filesystem::path(CC_FIXTURE_DIR) / "score" / "import-features.musicxml").wstring());
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(scoreFile), QUrl::fromLocalFile(QString::fromStdWString(wav.wstring()))});
    QDragEnterEvent enter(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &enter);
    QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &drop);
    REQUIRE(drop.isAccepted());

    f.actions.action(action::Id::CopyPredictKey)->trigger(); // inline: no job queue in this shell
    InlineMessage *message = nullptr; // the copy workspace's one (the window-level one above stays hidden)
    for (InlineMessage *candidate : shell.findChildren<InlineMessage *>()) {
        if (candidate->isVisibleTo(&shell)) {
            message = candidate;
        }
    }
    REQUIRE(message != nullptr);
    const QLabel *text = message->findChild<QLabel *>();
    REQUIRE(text != nullptr);
    REQUIRE(text->text().contains(QStringLiteral("D major")));
    QAbstractButton *accept = nullptr;
    for (QAbstractButton *button : message->findChildren<QAbstractButton *>()) {
        if (button->text() == QStringLiteral("받아들이기")) {
            accept = button;
        }
    }
    REQUIRE(accept != nullptr);
    accept->click();
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("키 D major"))); // both edits went in
    REQUIRE_FALSE(message->isVisibleTo(&shell));

    // the same recording through Basic Pitch: the grey roll fills, accept writes notes into the score
    f.actions.action(action::Id::CopyPredictNotes)->trigger();
    auto *dock = shell.findChild<CopyBottomDock *>();
    REQUIRE(dock != nullptr);
    REQUIRE_FALSE(dock->noteRoll()->notes().empty());
    REQUIRE(f.actions.action(action::Id::CopyPredictAccept)->isEnabled());
    f.actions.action(action::Id::FingeringCandidateNext)->trigger(); // the grey layer re-arranged
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("운지 패턴")));
    f.actions.action(action::Id::CopyPredictAccept)->trigger();
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("받아들임")));
    // D-3: the shown layer went to cache/predictions/<id>.json and comes back as the layer of that version
    const std::filesystem::path cacheDir = std::filesystem::temp_directory_path() / "copycoach-cache" / "predictions";
    bool cached = false;
    for (const auto &entry : std::filesystem::directory_iterator(cacheDir)) {
        const Result<project::PredictionCache> back = project::loadPredictionCache(entry.path());
        cached = cached || (back && back->notes && !back->notes->empty());
    }
    REQUIRE(cached);

    // and through ChordMini when the exported model is around: a grey D above the score, accept writes it
    const std::filesystem::path chordModel = std::filesystem::path(CC_CHORDMINI_DIR) / predict::chordMiniModel.name;
    if (!std::filesystem::exists(chordModel)) {
        SKIP("chordmini-2e1d.onnx not exported (tools/models/export_chordmini.py)");
    }
    const std::filesystem::path modelDir = f.userDir / "models" / "chordmini";
    std::filesystem::create_directories(modelDir);
    std::filesystem::copy_file(chordModel,
                               modelDir / chordModel.filename(),
                               std::filesystem::copy_options::overwrite_existing);
    f.actions.action(action::Id::CopyPredictChords)->trigger();
    ScoreView *scoreView = copyScoreView(shell);
    REQUIRE(scoreView != nullptr);
    REQUIRE_FALSE(scoreView->session().predictedChords.empty());
    REQUIRE(scoreView->session().predictedChords.front().text.starts_with('D'));
    f.actions.action(action::Id::CopyPredictAccept)->trigger();
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("예측 코드 받아들임")));
    REQUIRE_FALSE(scoreView->score().measures.front().chords.empty());
    REQUIRE(scoreView->session().predictedChords.empty()); // every measure was accepted, the layer is gone
}

TEST_CASE("shell: stem separation replaces the recording with its stems and the mixer drives them")
{
    const std::filesystem::path stemModel = std::filesystem::path(CC_SPLEETER_DIR) / separation::spleeterModel.name;
    if (!std::filesystem::exists(stemModel)) {
        SKIP("spleeter-4stems.onnx not exported (tools/models/export_spleeter.py)");
    }
    Fixture f;
    const std::filesystem::path modelDir = f.userDir / "models" / "spleeter";
    std::filesystem::create_directories(modelDir);
    std::filesystem::copy_file(stemModel,
                               modelDir / stemModel.filename(),
                               std::filesystem::copy_options::overwrite_existing);
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    const std::filesystem::path wav = f.userDir / "bassline.wav";
    {
        constexpr int rate = 44100;
        std::vector<float> stereo(static_cast<std::size_t>(rate) * 2 * 2, 0.0F);
        for (std::size_t i = 0; i < stereo.size() / 2; ++i) {
            const double t = static_cast<double>(i) / rate;
            const auto v = static_cast<float>(0.4 * std::sin(2.0 * std::numbers::pi * 55.0 * t));
            stereo[i * 2] = v;
            stereo[(i * 2) + 1] = v;
        }
        media::AudioFileWriter writer;
        REQUIRE(writer.open(wav, rate, 2, media::AudioFileFormat::WavFloat));
        REQUIRE(writer.write(stereo));
        REQUIRE(writer.close());
    }
    const QString scoreFile = QString::fromStdWString(
        (std::filesystem::path(CC_FIXTURE_DIR) / "score" / "import-features.musicxml").wstring());
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(scoreFile), QUrl::fromLocalFile(QString::fromStdWString(wav.wstring()))});
    QDragEnterEvent enter(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &enter);
    QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &drop);
    REQUIRE(drop.isAccepted());
    REQUIRE(audio.sourceCount() == 1);
    auto *mixer = shell.findChild<StemMixerPanel *>();
    REQUIRE(mixer != nullptr);
    REQUIRE_FALSE(mixer->hasStems());

    f.actions.action(action::Id::CopyStemSeparate)->trigger(); // inline: no job queue in this shell
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("스템 분리 완료 · Spleeter")));
    REQUIRE(audio.sourceCount() == 4);
    REQUIRE(mixer->stemCount() == 4);
    f.actions.action(action::Id::CopyStemMuteN, 2)->trigger();
    REQUIRE(mixer->isMuted(1));
    REQUIRE_FALSE(mixer->isMuted(0));
    f.actions.action(action::Id::CopyPredictNotes)->trigger(); // now over the "other" stem
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("음 예측")));
}

TEST_CASE("shell: at the hard minimum height the stem mixer keeps its rows under the inspector")
{
    // User 2026-11-16: the inspector's fixed-height boxes took the whole right column and the mixer dock
    // showed one squeezed row. The inspector scrolls now and the mixer dock is sized to its rows.
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.resize(1280, 660);
    shell.show();
    QTest::qWait(50);
    f.actions.action(action::Id::WorkspaceCopy)->trigger();
    auto *mixer = shell.findChild<StemMixerPanel *>();
    REQUIRE(mixer != nullptr);
    mixer->setStems(
        {QStringLiteral("보컬"), QStringLiteral("드럼"), QStringLiteral("베이스"), QStringLiteral("나머지")});
    if (mixer->isVisible()) {
        f.actions.action(action::Id::ViewDockStemMixer)->trigger(); // off, then on through the reveal
    }
    f.actions.action(action::Id::ViewDockStemMixer)->trigger();
    QTest::qWait(50);
    REQUIRE(shell.height() <= 660);
    REQUIRE(mixer->isVisible());
    const QRect shown = mixer->visibleRegion().boundingRect();
    const QDockWidget *mixerDock = nullptr;
    for (const QDockWidget *dock : shell.findChildren<QDockWidget *>()) {
        if (dock->objectName() == fromView(panel::idOf(panel::Id::DockStemMixer))) {
            mixerDock = dock;
        }
    }
    REQUIRE(mixerDock != nullptr);
    INFO("visible " << shown.height() << " of " << mixer->height() << ", min " << mixer->minimumSizeHint().height()
                    << " hint " << mixer->sizeHint().height() << " | dock h " << mixerDock->height() << " hint "
                    << mixerDock->sizeHint().height() << " min " << mixerDock->minimumSizeHint().height() << " frame h "
                    << mixerDock->widget()->height() << " hint " << mixerDock->widget()->sizeHint().height() << " min "
                    << mixerDock->widget()->minimumSizeHint().height() << " | shell " << shell.height() << " central "
                    << shell.centralWidget()->height() << " y " << mixerDock->y());
    REQUIRE(shown.height() == mixer->height()); // nothing clipped by the column
    REQUIRE(mixer->height() >= mixer->minimumSizeHint().height()); // the rows, not a sliver
    // Offscreen fonts are small; at 150 % the inspector's boxes alone pass 600 px, so it must be able to
    // shrink (scroll) rather than own the column.
    const QDockWidget *inspector = nullptr;
    for (const QDockWidget *dock : shell.findChildren<QDockWidget *>()) {
        if (dock->objectName() == fromView(panel::idOf(panel::Id::DockInspector))) {
            inspector = dock;
        }
    }
    REQUIRE(inspector != nullptr);
    INFO("inspector min " << inspector->widget()->minimumSizeHint().height());
    REQUIRE(inspector->widget()->minimumSizeHint().height() < 200);
}

TEST_CASE("shell: full screen, select all, go to measure, about and the stats export")
{
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    f.actions.action(action::Id::ViewFullscreen)->trigger();
    REQUIRE(shell.isFullScreen());
    f.actions.action(action::Id::ViewFullscreen)->trigger();
    REQUIRE_FALSE(shell.isFullScreen());

    const QString scoreFile = QString::fromStdWString(
        (std::filesystem::path(CC_FIXTURE_DIR) / "score" / "import-features.musicxml").wstring());
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(scoreFile)});
    QDragEnterEvent enter(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &enter);
    QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &drop);
    REQUIRE(drop.isAccepted());
    ScoreView *scoreView = copyScoreView(shell);
    REQUIRE(scoreView != nullptr);
    f.actions.action(action::Id::EditSelectAll)->trigger();
    const auto all = scoreView->selectedMeasures().value_or(std::pair<std::size_t, std::size_t>{9, 9});
    CHECK(all.first == 0);
    CHECK(all.second == scoreView->score().measures.size() - 1);

    // the palette turns "마디 2" into a row; running it moves the cursor and the selection
    auto *palette = shell.findChild<CommandPalette *>();
    REQUIRE(palette != nullptr);
    f.actions.action(action::Id::EditGoTo)->trigger();
    palette->input()->setText(QStringLiteral("마디 2"));
    REQUIRE(palette->model()->actionAt(0) == palette->model()->typedAction());
    REQUIRE(palette->model()->actionAt(0)->text().contains(QStringLiteral("마디 2")));
    palette->list()->setCurrentIndex(palette->model()->index(0, 0));
    palette->runCurrent();
    REQUIRE(scoreView->selectedMeasures() == std::pair<std::size_t, std::size_t>{1, 1});
    REQUIRE(shell.statusBar()->currentMessage() == QStringLiteral("마디 2"));

    // copy measure 1 onto measure 2 (the fixture has two), cut measure 1, undo both
    scoreView->setSelectedMeasures(std::pair<std::size_t, std::size_t>{0, 0});
    f.actions.action(action::Id::EditCopy)->trigger();
    scoreView->setSelectedMeasures(std::pair<std::size_t, std::size_t>{1, 1});
    f.actions.action(action::Id::EditPaste)->trigger();
    REQUIRE(scoreView->score().measures[1].beats.size() == scoreView->score().measures[0].beats.size());
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("붙여넣음")));
    INFO("after paste");
    REQUIRE(scoreView->document().pageCount() > 0);
    scoreView->setSelectedMeasures(std::pair<std::size_t, std::size_t>{0, 0});
    f.actions.action(action::Id::EditCut)->trigger();
    REQUIRE(scoreView->score().measures[0].beats.empty());
    f.actions.action(action::Id::EditUndo)->trigger();
    REQUIRE_FALSE(scoreView->score().measures[0].beats.empty());

    // typed palette rows edit the cursor's measure: meter, key, tempo, chord symbol, section
    const auto typedRun = [&](const QString &query) {
        palette->openWithQuery(query);
        palette->list()->setCurrentIndex(palette->model()->index(0, 0));
        palette->runCurrent();
    };
    REQUIRE(PaletteModel::typedRowOf(QStringLiteral("조표 Bb")).value_or(PaletteModel::TypedRow{}).kind
            == QStringLiteral("key"));
    REQUIRE_FALSE(PaletteModel::typedRowOf(QStringLiteral("hello")).has_value());
    typedRun(QStringLiteral("박자 3/4"));
    REQUIRE(scoreView->score().measures[1].timeSig == model::TimeSignature{3, 4}); // the cursor sits on measure 2
    typedRun(QStringLiteral("조표 Bb"));
    REQUIRE(scoreView->score().measures[1].keySig == model::KeySignature{-2, false});
    typedRun(QStringLiteral("템포 100"));
    REQUIRE(scoreView->score().measures[1].tempoBpm == 100.0);
    typedRun(QStringLiteral("코드 Dm7"));
    REQUIRE_FALSE(scoreView->score().measures[1].chords.empty());
    REQUIRE(std::ranges::any_of(scoreView->score().measures[1].chords, [](const model::ChordSymbol &c) {
        return c.text == "Dm7";
    }));
    typedRun(QStringLiteral("섹션 B Bridge"));
    REQUIRE(scoreView->score().sectionIndexAt(1).has_value());
    f.actions.setFocusContext(workspace::Context::Editor); // the bar check is an editor-context key
    f.actions.action(action::Id::EditorBarCheck)->trigger();
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("마디 길이 검사")));

    // view.zoom-in/out: the audio track unless the score has the focus
    auto *track = shell.findChild<AudioTrackView *>();
    REQUIRE(track != nullptr);
    REQUIRE(track->zoom() == 1.0);
    auto *focused = QApplication::focusWidget();
    if (focused != nullptr) {
        focused->clearFocus();
    }
    f.actions.action(action::Id::ViewZoomIn)->trigger();
    REQUIRE(track->zoom() == 2.0);
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("오디오 트랙")));
    f.actions.action(action::Id::ViewZoomOut)->trigger();
    REQUIRE(track->zoom() == 1.0);
    scoreView->setFocus();
    if (scoreView->hasFocus()) { // offscreen windows do not always take the focus
        f.actions.action(action::Id::ViewZoomIn)->trigger();
        REQUIRE(scoreView->zoom() == 1.25);
        REQUIRE(track->zoom() == 1.0);
    }
    f.actions.setFocusContext(workspace::Context::Copy);

    REQUIRE(scoreView->document().pageCount() > 0); // the edited score still engraves (fonts from the build tree)
    QPrinter pdf(QPrinter::ScreenResolution);
    pdf.setOutputFormat(QPrinter::PdfFormat);
    const std::filesystem::path pdfPath = f.userDir / "score.pdf";
    pdf.setOutputFileName(QString::fromStdWString(pdfPath.wstring()));
    shell.printScoreTo(pdf);
    REQUIRE(std::filesystem::exists(pdfPath));
    REQUIRE(std::filesystem::file_size(pdfPath) > 1000);
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("인쇄했습니다")));

    const std::filesystem::path exported = f.userDir / "exported.musicxml";
    shell.exportScoreTo(exported);
    REQUIRE(std::filesystem::exists(exported));
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("악보를 내보냈습니다")));

    f.actions.action(action::Id::HelpAbout)->trigger();
    bool aboutShown = false;
    for (const InlineMessage *message : shell.findChildren<InlineMessage *>()) {
        for (const QLabel *label : message->findChildren<QLabel *>()) {
            aboutShown = aboutShown || label->text().contains(QStringLiteral("CopyCoach"));
        }
    }
    REQUIRE(aboutShown);

    f.actions.action(action::Id::WorkspaceRoutine)->trigger(); // the plan action lives in the routine context
    f.actions.action(action::Id::RoutineTodayReassign)->trigger(); // a status line, whatever today is
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("키 ")));
    REQUIRE(f.actions.action(action::Id::FileExportStats)->isEnabled());
}

TEST_CASE("shell: a MusicXML file dropped on the window is imported into the copy workspace")
{
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.show();
    REQUIRE(shell.activeWorkspace() == workspace::Id::Routine);
    const QString fixture = QString::fromStdWString(
        (std::filesystem::path(CC_FIXTURE_DIR) / "score" / "import-features.musicxml").wstring());
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(fixture)});
    QDragEnterEvent enter(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &enter);
    REQUIRE(enter.isAccepted());
    QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &drop);
    REQUIRE(drop.isAccepted());
    REQUIRE(shell.activeWorkspace() == workspace::Id::Copy);
    REQUIRE(shell.windowTitle().contains(QStringLiteral("저장되지 않은 프로젝트")));

    // a video file: a video version, its audio extracted inline (no job queue here), the video dock shown
    const QString video =
        QString::fromStdWString((std::filesystem::path(CC_FIXTURE_DIR) / "video" / "gray-steps.mp4").wstring());
    QMimeData videoMime;
    videoMime.setUrls({QUrl::fromLocalFile(video)});
    QDragEnterEvent videoEnter(QPointF(10, 10), Qt::CopyAction, &videoMime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &videoEnter);
    REQUIRE(videoEnter.isAccepted());
    QDropEvent videoDrop(QPointF(10, 10), Qt::CopyAction, &videoMime, Qt::LeftButton, Qt::NoModifier);
    REQUIRE(shell.findChild<QDockWidget *>(QStringLiteral("dock.video"))->isHidden());
    QApplication::sendEvent(&shell, &videoDrop);
    REQUIRE(videoDrop.isAccepted());
    REQUIRE_FALSE(shell.findChild<QDockWidget *>(QStringLiteral("dock.video"))->isHidden());
    REQUIRE(f.actions.action(action::Id::ViewDockVideo)->isEnabled());
    REQUIRE(audio.copyMode()); // the extracted audio was loaded as the recording

    QMimeData other;
    other.setUrls({QUrl::fromLocalFile(QStringLiteral("C:/nope.txt"))});
    QDragEnterEvent refused(QPointF(10, 10), Qt::CopyAction, &other, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &refused);
    REQUIRE_FALSE(refused.isAccepted());
}

TEST_CASE("shell: a BS-RoFormer separation through the job queue finishes and gives the button back")
{
    // User 2026-11-17: "the button is disabled" after starting a separation with the research model. The
    // app's path: the StemSeparation job on the queue's worker thread, WebGPU when a device answers.
    const std::filesystem::path model = std::filesystem::path(CC_BS_ROFORMER_DIR) / separation::roformerFileName;
    if (!std::filesystem::exists(model)) {
        SKIP("bs_roformer.onnx not present (tools/models/export_bs_roformer.py)");
    }
    Fixture f;
    const std::filesystem::path modelDir = f.userDir / "models" / "bs_roformer";
    std::filesystem::create_directories(modelDir);
    std::filesystem::copy_file(model, modelDir / model.filename(), std::filesystem::copy_options::overwrite_existing);
    AudioService audio(f.paths, f.settings);
    JobService jobs;
    Shell shell(ShellContext{&f.paths,
                             &f.theme,
                             &f.settings,
                             &f.actions,
                             &audio,
                             &f.session,
                             &f.keymap,
                             nullptr,
                             nullptr,
                             &jobs});
    shell.show();
    const std::filesystem::path wav = f.userDir / "roformer-mix.wav";
    {
        constexpr int rate = 44100;
        std::vector<float> stereo(static_cast<std::size_t>(rate) * 2 * 2, 0.0F);
        for (std::size_t i = 0; i < stereo.size() / 2; ++i) {
            const double t = static_cast<double>(i) / rate;
            stereo[i * 2] = static_cast<float>(0.4 * std::sin(2.0 * std::numbers::pi * 55.0 * t));
            stereo[(i * 2) + 1] = stereo[i * 2];
        }
        media::AudioFileWriter writer;
        REQUIRE(writer.open(wav, rate, 2, media::AudioFileFormat::WavFloat));
        REQUIRE(writer.write(stereo));
        REQUIRE(writer.close());
    }
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(QString::fromStdWString(wav.wstring()))});
    QDragEnterEvent enter(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &enter);
    QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &drop);
    REQUIRE(drop.isAccepted());
    REQUIRE(audio.sourceCount() == 1);
    auto *mixer = shell.findChild<StemMixerPanel *>();
    REQUIRE(mixer != nullptr);
    f.actions.action(action::Id::CopyStemSeparate)->trigger();
    REQUIRE_FALSE(mixer->separateButton()->isEnabled()); // busy while the job runs
    constexpr int patienceMs = 300000;
    int waited = 0;
    while (!mixer->separateButton()->isEnabled() && !mixer->hasStems() && waited < patienceMs) {
        QTest::qWait(200);
        waited += 200;
    }
    INFO("status: " << shell.statusBar()->currentMessage().toStdString() << " after " << waited << " ms");
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("스템 분리 완료 · BS-RoFormer")));
    REQUIRE(audio.sourceCount() == 6);
    REQUIRE(mixer->stemCount() == 6);
    std::filesystem::remove(modelDir / model.filename()); // the Spleeter case in this binary must not find it
}

TEST_CASE("instrument panel: the avoid note sounding now turns light, the other avoid notes stay black")
{
    // User 2026-12-10: every avoid dot was black, sounding or not, so the place in the run was lost on one.
    Fixture f;
    f.session.setModule("01");
    f.session.setOption("mode", "7"); // Locrian: the b2 is the avoid note
    f.settings.setValue(setting::Key::ViewAvoidNotes, nlohmann::json(true));
    InstrumentPanel panel(f.theme, f.settings, f.session);
    const auto litCount = [&panel] {
        return std::ranges::count_if(panel.fretboard()->scene().dots, [](const FretDot &dot) {
            return dot.avoid && dot.fill != QColor(Qt::black);
        });
    };
    REQUIRE(litCount() == 0); // stopped: all of them black
    bool found = false;
    for (int tick = 0; tick < 40000 && !found; tick += 120) {
        f.session.setPlayingTick(tick);
        found = litCount() == 1;
    }
    REQUIRE(found);
    const auto &dots = panel.fretboard()->scene().dots;
    REQUIRE(std::ranges::any_of(dots, [](const FretDot &dot) {
        return dot.avoid && dot.fill == QColor(Qt::black);
    }));
}

TEST_CASE("shell: the rudiment module names its pair and crossing, and the fourth module action opens it")
{
    // docs/features/rudiment.md sections 2 and 3 (user 2026-12-10).
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.resize(1280, 720);
    shell.show();
    QTest::qWait(50);
    f.actions.action(action::Id::RoutineModuleN, 4)->trigger(); // Ctrl+Alt+4: the fourth module is "05"
    QTest::qWait(50);
    REQUIRE(f.session.state().moduleId == "05");
    auto *head = shell.findChild<ModuleHead *>();
    REQUIRE(head != nullptr);
    const QString key = keyLabel(f.session.state().currentKey);
    REQUIRE(head->moduleText() == QStringLiteral("루디먼트 · %1 5·4번 줄 · 아웃사이드").arg(key));
    REQUIRE(head->timeText() == QStringLiteral("00:00 / 05:00"));
    // Arp / Chord means nothing for a picking pattern: the 재생 group is not shown here (user 2026-12-10)
    const auto chordButton = [&shell]() -> QToolButton * {
        for (QToolButton *button : shell.findChildren<QToolButton *>()) {
            if (button->accessibleName() == QStringLiteral("재생 방식 Chord")) {
                return button;
            }
        }
        return nullptr;
    };
    REQUIRE(chordButton() != nullptr);
    REQUIRE_FALSE(chordButton()->isVisible());
    f.session.setModule("02");
    QTest::qWait(20);
    REQUIRE(chordButton()->isVisible()); // back on a chord module
    f.session.setModule("05");
    QTest::qWait(20);
    REQUIRE_FALSE(chordButton()->isVisible());
    f.session.setOption("start", "up");
    REQUIRE(head->moduleText() == QStringLiteral("루디먼트 · %1 5·4번 줄 · 인사이드").arg(key));
    f.session.setOption("notes", "2");
    f.session.setOption("pair", "32");
    REQUIRE(head->moduleText() == QStringLiteral("루디먼트 · %1 3·2번 줄 · 번갈아").arg(key));
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    const auto *scoreLine = shell.findChild<RoutineScoreStrip *>();
    const auto shoot = [&](const QString &name) { // for eyes: the dots, the stroke signs, the option rows
        QTest::qWait(300); // the strip engraves off the event loop
        // the one-line score is as tall as its engraving after every change of module and mode: a shorter pane
        // showed a scroll bar beside one line of music (2026-12-15). The pane follows once the layout has settled,
        // which under a full test run can take longer than one wait.
        for (int tries = 0; tries < 40 && scoreLine->height() != scoreLine->wantedHeight(); ++tries) {
            QTest::qWait(50);
        }
        REQUIRE(scoreLine->height() == scoreLine->wantedHeight());
        REQUIRE(shell.grab().save(shots.filePath(name)));
    };
    f.session.setMode("three-string");
    REQUIRE(head->moduleText() == QStringLiteral("루디먼트 · %1 세 줄 롤 · 포워드").arg(key));
    shoot(QStringLiteral("rudiment-roll.png"));
    f.session.setMode("pedal-tone");
    REQUIRE(head->moduleText() == QStringLiteral("루디먼트 · %1 페달 · 5·4번 줄 · 아웃사이드").arg(key));
    shoot(QStringLiteral("rudiment-pedal.png"));
    f.session.setMode("two-string");
    f.session.setOption("notes", "3");
    f.session.setOption("pair", "54");
    f.session.setOption("start", "down");
    shoot(QStringLiteral("rudiment-shell.png"));
    // three to six strings, in a row or skipping (user 2026-12-15)
    f.session.setMode("multi-string");
    REQUIRE(f.session.state().options.at("span") == "64"); // the first value is the default
    REQUIRE(head->moduleText().startsWith(QStringLiteral("루디먼트 · %1 6~4번 줄 · ").arg(key)));
    f.session.setOption("span", "61");
    f.session.setOption("per", "2");
    // each change inside the run is inside picking; the jump back from string 1 to string 6 is the other kind
    REQUIRE(head->moduleText() == QStringLiteral("루디먼트 · %1 6~1번 줄 · 번갈아").arg(key));
    REQUIRE(f.session.slotList().front().pattern.size() == 12); // six strings, two notes each
    shoot(QStringLiteral("rudiment-multi.png"));
    f.session.setOption("skip", "on");
    REQUIRE(head->moduleText() == QStringLiteral("루디먼트 · %1 6~1번 줄 · 건너뛰기 · 번갈아").arg(key));
    REQUIRE(f.session.slotList().front().pattern.size() == 16); // 6 4 5 3 4 2 3 1
    shoot(QStringLiteral("rudiment-multi-skip.png"));
}

TEST_CASE("shell: a Guitar Pro file dropped on the window is imported into the copy workspace")
{
    // docs/features/lick.md section 14 (user 2026-12-11): .gp (Guitar Pro 7 / 8) is read directly.
    Fixture f;
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.resize(1280, 720);
    shell.show();
    const std::filesystem::path file = std::filesystem::path(CC_FIXTURE_DIR) / "score" / "gp-fixture.gp";
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(QString::fromStdWString(file.wstring()))});
    QDragEnterEvent enter(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &enter);
    REQUIRE(enter.isAccepted());
    QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &drop);
    REQUIRE(drop.isAccepted());
    REQUIRE(shell.activeWorkspace() == workspace::Id::Copy);
    QTest::qWait(400); // the score engraves off the event loop
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    REQUIRE(shell.grab().save(shots.filePath(QStringLiteral("gp-import.png")))); // for eyes: staff + TAB of the fixture
    // the status line counts what came in: four bars, one track, two warnings (a grace note, a muted note)
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("마디 4")));
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("경고 2")));
}

namespace
{

/// Where a pane of the routine centre stands in the window.
QRect paneRect(const Shell &shell, panel::Id id)
{
    const QDockWidget *pane = shell.findChild<RoutinePanes *>()->pane(id);
    return {pane->mapTo(&shell, QPoint(0, 0)), pane->size()};
}

void saveShot(Shell &shell, const QString &name)
{
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    REQUIRE(shell.grab().save(shots.filePath(name)));
}

} // namespace

TEST_CASE("shell: routine panes stand board, keys, score, and the score line follows its engraving")
{
    using panel::Id;
    Fixture f;
    f.settings.setValue(setting::Key::ViewKeyboardStrip, nlohmann::json(true));
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.resize(1280, 720);
    shell.show();
    QTest::qWait(300);
    const auto *panes = shell.findChild<RoutinePanes *>();
    REQUIRE(panes != nullptr);
    REQUIRE(paneRect(shell, Id::PaneFretboard).top() < paneRect(shell, Id::PaneKeyboard).top());
    REQUIRE(paneRect(shell, Id::PaneKeyboard).top() < paneRect(shell, Id::PaneScore).top());
    for (const Id id : {Id::PaneFretboard, Id::PaneKeyboard, Id::PaneScore}) {
        REQUIRE(paneRect(shell, id).width() == panes->width()); // a column: each pane the whole width
    }
    REQUIRE(paneRect(shell, Id::PaneFretboard).top() == panes->mapTo(&shell, QPoint(0, 0)).y());
    REQUIRE(paneRect(shell, Id::PaneScore).bottom() == panes->mapTo(&shell, QPoint(0, panes->height() - 1)).y());
    const auto *strip = shell.findChild<RoutineScoreStrip *>();
    REQUIRE(strip->wantedHeight() > 0);
    REQUIRE(strip->height() == strip->wantedHeight()); // one line, exactly as tall as it is engraved
    const int oneStaff = strip->height();
    saveShot(shell, QStringLiteral("panes-default.png"));

    // a taller window is the board's gain alone: the score line and the keys keep their heights
    const int keysHeight = paneRect(shell, Id::PaneKeyboard).height();
    const int boardHeight = paneRect(shell, Id::PaneFretboard).height();
    shell.resize(1280, 900);
    QTest::qWait(300);
    REQUIRE(strip->height() == oneStaff);
    REQUIRE(paneRect(shell, Id::PaneKeyboard).height() == keysHeight);
    REQUIRE(paneRect(shell, Id::PaneFretboard).height() == boardHeight + 180);
    shell.resize(1280, 720);
    QTest::qWait(300);
    REQUIRE(strip->height() == oneStaff);
    REQUIRE(paneRect(shell, Id::PaneFretboard).height() == boardHeight);

    f.settings.setValue(setting::Key::ViewRoutineStaff, QStringLiteral("both"));
    QTest::qWait(400);
    REQUIRE(strip->wantedHeight() > oneStaff);
    REQUIRE(strip->height() == strip->wantedHeight()); // the taller line took its room from the board
    f.settings.setValue(setting::Key::ViewRoutineStaff, QStringLiteral("notation"));
    QTest::qWait(400);
    REQUIRE(strip->height() == oneStaff);

    // the view toggles put panes away: the score line, the keys, and the board with the keys
    f.settings.setValue(setting::Key::ViewScoreStrip, nlohmann::json(false));
    REQUIRE(panes->pane(Id::PaneScore)->isHidden());
    f.settings.setValue(setting::Key::ViewScoreStrip, nlohmann::json(true));
    REQUIRE_FALSE(panes->pane(Id::PaneScore)->isHidden());
    f.actions.action(action::Id::ViewDockInstrument)->trigger();
    REQUIRE(panes->pane(Id::PaneFretboard)->isHidden());
    REQUIRE(panes->pane(Id::PaneKeyboard)->isHidden());
    REQUIRE_FALSE(panes->pane(Id::PaneScore)->isHidden());
    f.actions.action(action::Id::ViewDockInstrument)->trigger();
    REQUIRE_FALSE(panes->pane(Id::PaneFretboard)->isHidden());
}

TEST_CASE("shell: a lick file dropped on the lick module is registered, and its score stands on top")
{
    using panel::Id;
    Fixture f;
    std::filesystem::remove_all(f.userDir / "licks");
    f.settings.setValue(setting::Key::ViewKeyboardStrip, nlohmann::json(true));
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.resize(1280, 720);
    shell.show();
    f.session.setModule("06");
    QTest::qWait(300);
    REQUIRE(f.session.slotList().empty()); // nothing registered yet
    f.actions.action(action::Id::TransportPlayPause)->trigger(); // an empty lick list: play is harmless
    QTest::qWait(200);
    f.actions.action(action::Id::TransportStop)->trigger();
    QTest::qWait(50);

    const std::filesystem::path file = std::filesystem::path(CC_FIXTURE_DIR) / "score" / "gp-fixture.gp";
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(QString::fromStdWString(file.wstring()))});
    QDragEnterEvent enter(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &enter);
    REQUIRE(enter.isAccepted());
    QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &drop);
    REQUIRE(drop.isAccepted());
    REQUIRE(shell.activeWorkspace() == workspace::Id::Routine); // a lick, not a song to copy
    REQUIRE(shell.statusBar()->currentMessage() == QStringLiteral("릭 등록 · 2개"));
    REQUIRE(f.session.lick() != nullptr);
    REQUIRE(f.session.slotList().size() == 2); // the lick's two bars
    REQUIRE(std::filesystem::exists(f.userDir / "licks" / "files" / f.session.lick()->file));
    QTest::qWait(400);

    // the score on top and the bigger of the two; the board and the keys under it
    REQUIRE(paneRect(shell, Id::PaneScore).top() < paneRect(shell, Id::PaneFretboard).top());
    REQUIRE(paneRect(shell, Id::PaneFretboard).top() < paneRect(shell, Id::PaneKeyboard).top());
    REQUIRE(paneRect(shell, Id::PaneScore).height() > paneRect(shell, Id::PaneFretboard).height());
    const auto *panel = shell.findChild<InstrumentPanel *>();
    REQUIRE_FALSE(panel->fretboard()->scene().dots.empty()); // the lick's positions on the board
    saveShot(shell, QStringLiteral("panes-lick.png"));

    // the other modules keep their own column
    f.session.setModule("02");
    QTest::qWait(200);
    REQUIRE(paneRect(shell, Id::PaneFretboard).top() < paneRect(shell, Id::PaneScore).top());
    std::filesystem::remove_all(f.userDir / "licks");
}

TEST_CASE("shell: each module keeps its own pane arrangement, through a restart, until the layout is reset")
{
    using panel::Id;
    Fixture f;
    f.settings.clearPaneStates();
    f.settings.setValue(setting::Key::ViewKeyboardStrip, nlohmann::json(true));
    AudioService audio(f.paths, f.settings);
    // "As it was left": the keys beside the board, on its right, about a third of the width. Not to the pixel: the
    // width the panes have between the two side docks is not the same before and after a visit to another module
    // when the inspector's width follows its text (without real fonts, as on the build server, the keys came back
    // 19 px wider and the build failed on a 2 px tolerance, 2026-12-17).
    const auto sideBySideThird = [](const Shell &shell) {
        const QRect keys = paneRect(shell, Id::PaneKeyboard);
        const QRect board = paneRect(shell, Id::PaneFretboard);
        const int whole = shell.findChild<RoutinePanes *>()->width();
        return keys.left() > board.left() && keys.top() == board.top() && keys.width() > whole / 4
            && keys.width() < whole * 2 / 5;
    };
    {
        Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
        shell.resize(1280, 720);
        shell.show();
        QTest::qWait(300);
        auto *panes = shell.findChild<RoutinePanes *>();
        // module 02: the keys to the right of the board, a third of the width
        panes->splitDockWidget(panes->pane(Id::PaneFretboard), panes->pane(Id::PaneKeyboard), Qt::Horizontal);
        panes->resizeDocks({panes->pane(Id::PaneFretboard), panes->pane(Id::PaneKeyboard)},
                           {panes->width() * 2 / 3, panes->width() / 3},
                           Qt::Horizontal);
        QTest::qWait(300);
        REQUIRE(paneRect(shell, Id::PaneKeyboard).left() > paneRect(shell, Id::PaneFretboard).left());
        REQUIRE(paneRect(shell, Id::PaneKeyboard).top() == paneRect(shell, Id::PaneFretboard).top());
        REQUIRE(std::abs(paneRect(shell, Id::PaneKeyboard).width() - (panes->width() / 3)) <= 8);
        saveShot(shell, QStringLiteral("panes-moved.png"));

        f.session.setModule("01"); // another module: its own (default) column
        QTest::qWait(300);
        REQUIRE(paneRect(shell, Id::PaneFretboard).top() < paneRect(shell, Id::PaneKeyboard).top());
        REQUIRE(paneRect(shell, Id::PaneKeyboard).width() == panes->width());
        f.session.setModule("02"); // and back: as it was left
        QTest::qWait(300);
        REQUIRE(sideBySideThird(shell));
        shell.close(); // the way out writes the arrangement on screen
    }
    REQUIRE(f.settings.save());
    Settings reloaded(f.userDir);
    REQUIRE(reloaded.load());
    REQUIRE_FALSE(reloaded.paneState("02").isEmpty());
    REQUIRE(reloaded.paneState("02") == f.settings.paneState("02")); // layout.json carries it

    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.resize(1280, 720);
    shell.show();
    QTest::qWait(300);
    REQUIRE(sideBySideThird(shell));

    f.actions.action(action::Id::ViewResetLayout)->trigger();
    QTest::qWait(300);
    REQUIRE(paneRect(shell, Id::PaneFretboard).top() < paneRect(shell, Id::PaneKeyboard).top());
    REQUIRE(paneRect(shell, Id::PaneKeyboard).top() < paneRect(shell, Id::PaneScore).top());
    REQUIRE(f.settings.paneState("01").isEmpty());
    f.settings.clearPaneStates(); // the fixture's folder is shared by the tests of this file
    REQUIRE(f.settings.save());
}

TEST_CASE("shell: the whole-progression view redraws the board where its dots stand")
{
    // User 2026-12-11 "전체 진행 버튼 클릭 시 지판 UI 깨짐": the chord names under the board take a row, the board
    // moves up and gets tighter, but the cached picture of the wood and strings was kept by size alone, so the dots
    // stood between the strings. The picture after the switch must be the one a fresh board gives.
    Fixture f;
    f.settings.clearPaneStates();
    f.settings.setValue(setting::Key::ViewFretboardWhole, nlohmann::json(false));
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.resize(1280, 720);
    shell.show();
    QTest::qWait(300);
    FretboardView *board = shell.findChild<InstrumentPanel *>()->fretboard();
    const QImage current = board->grab().toImage();
    for (const bool whole : {true, false}) {
        f.settings.setValue(setting::Key::ViewFretboardWhole, nlohmann::json(whole));
        QTest::qWait(100);
        REQUIRE(board->scene().names.empty() != whole);
        const QImage switched = board->grab().toImage();
        const Wood wood = board->wood();
        board->setWood(wood == Wood::Maple ? Wood::Ebony : Wood::Maple); // drops the cached board
        board->setWood(wood);
        REQUIRE(switched == board->grab().toImage());
        if (whole) {
            saveShot(shell, QStringLiteral("panes-whole.png"));
        }
    }
    REQUIRE(board->grab().toImage() == current); // and back as it was
}

TEST_CASE("shell: a file dropped on the rhythm module is registered as rhythm patterns")
{
    Fixture f;
    std::filesystem::remove_all(f.userDir / "rhythms");
    std::filesystem::remove_all(f.userDir / "licks");
    AudioService audio(f.paths, f.settings);
    Shell shell(ShellContext{&f.paths, &f.theme, &f.settings, &f.actions, &audio, &f.session, &f.keymap});
    shell.resize(1280, 720);
    shell.show();
    f.session.setModule("07");
    QTest::qWait(200);
    auto *head = shell.findChild<ModuleHead *>();
    // the app's own patterns are there before anything is registered (user 2026-12-15, data/rhythms)
    REQUIRE(f.session.phrase(routine::PhraseKind::Rhythm) != nullptr);
    REQUIRE_FALSE(f.session.slotList().empty());
    REQUIRE_FALSE(head->moduleText().contains(QStringLiteral("등록한 리듬 없음")));
    // a page at a time, the score first like a lick's (user 2026-12-16): the first page's ten patterns of four
    // bars, named by its topic and its numbers, each pattern a line of the score
    using Id = panel::Id;
    REQUIRE(f.session.slotList().size() == 40);
    REQUIRE_FALSE(head->moduleText().contains(QStringLiteral("1~10"))); // the topic alone: no numbers
    REQUIRE(paneRect(shell, Id::PaneScore).top() < paneRect(shell, Id::PaneFretboard).top());
    REQUIRE(paneRect(shell, Id::PaneScore).height() > paneRect(shell, Id::PaneFretboard).height());
    const auto *page = shell.findChild<RoutineScoreStrip *>();
    REQUIRE(page->view()->document().pageCount() == 1);
    REQUIRE(page->wantedHeight() > page->height()); // ten lines of music: the pane scrolls
    saveShot(shell, QStringLiteral("rhythm-page.png"));

    // the clef and the key stand on the first line only, in the routine's score and in the copy view's alike
    // (user 2026-12-17 "카피도 그렇게 해")
    const QList<ScoreView *> scoreViews = shell.findChildren<ScoreView *>();
    REQUIRE(scoreViews.size() == 2);
    for (const ScoreView *view : scoreViews) {
        REQUIRE(view->meiOptions().signaturesOnFirstSystemOnly);
    }

    // a click on a pattern's number picks it: only the picked are played, the rest of the page goes pale
    // (user 2026-12-16 "A ㄱㄱ", rhythm.md section 19)
    ScoreView *sheet = page->view();
    const auto labelOf = [sheet](std::size_t section) { // the handle before the pattern's line
        const std::optional<QRectF> head = sheet->sectionHeadRect(section);
        REQUIRE(head.has_value());
        return head->center().toPoint();
    };
    // the line above the music: 쪽 is up, 고른 것 waits for a pick, and a sentence says how to pick
    PickBar *bar = page->pickBar();
    REQUIRE(bar->isVisible());
    REQUIRE(bar->pageButton()->isChecked());
    REQUIRE(bar->clearButton()->isHidden());
    REQUIRE(bar->note()->text().contains(QStringLiteral("체크 칸")));
    bar->pickedButton()->click(); // nothing picked yet: it says how, and 쪽 stays up
    REQUIRE(shell.statusBar()->currentMessage().contains(QStringLiteral("체크 칸을 눌러")));
    REQUIRE(bar->pageButton()->isChecked());
    REQUIRE_FALSE(f.session.showingPicked());

    // a block like Guitar Pro's, by the beat (user 2026-12-16): press on a note, drag to another, and only that
    // stretch is played; the engine stands at its start; Shift + click runs it on; a plain click drops it.
    // Page 1: pattern 1 is "w | rw | w | rw", pattern 2 "h h | rh h | h rh | h h" (bars 4 to 7).
    const auto notePoint = [sheet](std::size_t measure, std::size_t beat) {
        const model::Beat &at = sheet->score().measures[measure].beats[beat];
        const std::string id = at.rest ? "bs-" + at.id : "ns-" + at.notes.front().id;
        const std::optional<QRectF> box = sheet->rectFor(id);
        REQUIRE(box.has_value());
        return box->center().toPoint();
    };
    const auto dragTo = [sheet](QPoint point) {
        QMouseEvent drag(QEvent::MouseMove,
                         QPointF(point),
                         QPointF(sheet->viewport()->mapToGlobal(point)),
                         Qt::NoButton,
                         Qt::LeftButton, // held
                         Qt::NoModifier);
        QApplication::sendEvent(sheet->viewport(), &drag);
    };
    const std::int64_t wholeTicks = audio.lengthTicks();
    const std::int64_t barTicks = wholeTicks / 40;
    // the clef and the time signature the page starts with are no part of a block that starts there (user
    // 2026-12-16): what stands before the first note looks the same with the block as without
    const QRectF firstBar = sheet->rectFor("m-" + sheet->score().measures[0].id).value_or(QRectF());
    const QRect signatures(static_cast<int>(firstBar.left()),
                           static_cast<int>(firstBar.top()) - 10,
                           notePoint(0, 0).x() - static_cast<int>(firstBar.left()) - 14,
                           static_cast<int>(firstBar.height()) + 20);
    REQUIRE(signatures.width() > 20);
    const QImage signaturesBefore = sheet->viewport()->grab(signatures).toImage();
    QTest::mousePress(sheet->viewport(), Qt::LeftButton, Qt::NoModifier, notePoint(0, 0));
    dragTo(notePoint(1, 0));
    QTest::mouseRelease(sheet->viewport(), Qt::LeftButton, Qt::NoModifier, notePoint(1, 0));
    REQUIRE(f.session.playBlock() == std::optional(std::pair<model::Tick, model::Tick>{0, 2 * barTicks}));
    QTest::qWait(30);
    REQUIRE(sheet->viewport()->grab(signatures).toImage() == signaturesBefore);
    saveShot(shell, QStringLiteral("rhythm-block-line-start.png"));
    QTest::mousePress(sheet->viewport(), Qt::LeftButton, Qt::NoModifier, notePoint(4, 1)); // bar 5, second half
    dragTo(notePoint(5, 1)); // to bar 6's half note
    QTest::mouseRelease(sheet->viewport(), Qt::LeftButton, Qt::NoModifier, notePoint(5, 1));
    using Stretch = std::pair<model::Tick, model::Tick>;
    const model::Tick half = barTicks / 2;
    REQUIRE(f.session.playBlock() == std::optional(Stretch{(4 * barTicks) + half, 6 * barTicks})); // a bar and a half
    REQUIRE(audio.lengthTicks() == wholeTicks); // the engine keeps the page and loops the stretch
    REQUIRE(audio.loopStartTick() == (4 * barTicks) + half);
    REQUIRE(audio.loopEndTick() == 6 * barTicks);
    QTest::qWait(50);
    saveShot(shell, QStringLiteral("rhythm-block.png"));
    dragTo(notePoint(4, 0)); // back past where it started: the block turns round its first beat
    REQUIRE(f.session.playBlock() == std::optional(Stretch{4 * barTicks, 5 * barTicks}));
    QTest::mouseClick(sheet->viewport(), Qt::LeftButton, Qt::ShiftModifier, notePoint(6, 0)); // Shift: on to bar 7
    REQUIRE(f.session.playBlock() == std::optional(Stretch{(4 * barTicks) + half, (6 * barTicks) + half}));
    QTest::mouseClick(sheet->viewport(), Qt::LeftButton, Qt::NoModifier, notePoint(8, 0));
    REQUIRE_FALSE(f.session.playBlock().has_value());
    REQUIRE(audio.loopStartTick() == 0);
    REQUIRE(audio.loopEndTick() == wholeTicks);

    QAction *unpick = f.actions.action(action::Id::RoutineRhythmUnpick);
    const std::int64_t pageTicks = audio.lengthTicks();
    QTest::mouseClick(sheet->viewport(), Qt::LeftButton, Qt::NoModifier, labelOf(1));
    REQUIRE(f.session.pickedPatterns() == std::vector<std::string>{"2"});
    REQUIRE(audio.lengthTicks() == pageTicks / 10); // one pattern of the page's ten
    REQUIRE(f.session.slotList().size() == 40); // the page stays on screen
    // the engine starts at its own tick 0, which is where pattern 2 stands in the page
    const model::Tick patternTicks = pageTicks / 10;
    REQUIRE(f.session.shownTick(0) == patternTicks);
    REQUIRE(f.session.playTick(patternTicks + 7) == 7);
    QTest::mouseClick(sheet->viewport(), Qt::LeftButton, Qt::ShiftModifier, labelOf(3)); // Shift: through to 4
    REQUIRE(f.session.pickedPatterns() == std::vector<std::string>{"2", "3", "4"});
    REQUIRE(audio.lengthTicks() == 3 * patternTicks);
    QTest::mouseClick(sheet->viewport(), Qt::LeftButton, Qt::NoModifier, labelOf(2)); // again: off
    REQUIRE(f.session.pickedPatterns() == std::vector<std::string>{"2", "4"});
    REQUIRE(f.session.shownTick(patternTicks) == 3 * patternTicks); // the line jumps over pattern 3
    QTest::qWait(50);
    saveShot(shell, QStringLiteral("rhythm-picked.png"));
    f.session.setMode("scale"); // the same page in another mode: the picks stay
    REQUIRE(f.session.pickedPatterns().size() == 2);
    f.session.setMode("one-note");
    // the picked together (고른 것 on the line above the music): the score is theirs alone, the head line says
    // how many, and no number stands on the score
    REQUIRE(bar->note()->text() == QStringLiteral("고른 패턴 2개"));
    REQUIRE(bar->pickedButton()->isEnabled());
    bar->pickedButton()->click();
    REQUIRE(f.session.showingPicked());
    REQUIRE(bar->pickedButton()->isChecked());
    REQUIRE_FALSE(sheet->rectFor("sd-" + sheet->score().sections[0].id).has_value());
    REQUIRE(f.session.slotList().size() == 8);
    REQUIRE(head->moduleText().contains(QStringLiteral("고른 패턴 2개")));
    REQUIRE(audio.lengthTicks() == 2 * patternTicks);
    QTest::qWait(900); // the docks settle and the score is engraved again at the pane's width
    saveShot(shell, QStringLiteral("rhythm-picked-together.png"));
    f.actions.action(action::Id::RoutineRhythmPickedView)->trigger(); // the palette's way back
    REQUIRE_FALSE(f.session.showingPicked());
    REQUIRE(bar->pageButton()->isChecked());
    REQUIRE(f.session.slotList().size() == 40);
    bar->clearButton()->click();
    REQUIRE(f.session.pickedPatterns().empty());
    REQUIRE(bar->clearButton()->isHidden());
    f.session.togglePattern("1");
    unpick->trigger(); // the palette's 비우기
    REQUIRE(f.session.pickedPatterns().empty());

    // a page marked swing: 스윙 is the feel selected, and its patterns say "Swing feel" where a number used to stand
    QListWidget *pages = nullptr;
    for (QListWidget *list : shell.findChildren<QListWidget *>()) {
        pages = list->accessibleName() == QStringLiteral("리듬 목록") ? list : pages;
    }
    REQUIRE(pages != nullptr);
    REQUIRE_FALSE(pages->item(0)->text().contains(QStringLiteral("1~10")));
    pages->setCurrentRow(34); // the page that starts at pattern 341
    REQUIRE(f.session.phrase(routine::PhraseKind::Rhythm)->id == "builtin-341");
    REQUIRE(f.session.state().options.at("feel") == "swing");
    REQUIRE(f.session.buildScore().sections.front().name == "Swing feel");
    QTest::qWait(600);
    REQUIRE(sheet->rectFor("sd-" + sheet->score().sections[0].id).has_value()); // the words are on the score
    saveShot(shell, QStringLiteral("rhythm-swing.png"));
    pages->setCurrentRow(0);
    REQUIRE(f.session.state().options.at("feel") == "straight");
    REQUIRE(audio.lengthTicks() == pageTicks);
    const std::filesystem::path file = std::filesystem::path(CC_FIXTURE_DIR) / "score" / "gp-fixture.gp";
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(QString::fromStdWString(file.wstring()))});
    QDragEnterEvent enter(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &enter);
    QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&shell, &drop);
    REQUIRE(drop.isAccepted());
    REQUIRE(shell.activeWorkspace() == workspace::Id::Routine);
    REQUIRE(shell.statusBar()->currentMessage() == QStringLiteral("리듬 등록 · 1개"));
    REQUIRE(f.session.slotList().size() == 4); // the pattern's four bars
    REQUIRE(f.session.lick() == nullptr); // nothing went to the licks
    REQUIRE(std::filesystem::exists(f.userDir / "rhythms" / "files"));
    REQUIRE_FALSE(std::filesystem::exists(f.userDir / "licks" / "files"));
    const QString key = keyLabel(f.session.state().currentKey);
    REQUIRE(head->moduleText() == QStringLiteral("리듬 · %1 CopyCoach fixture Lick 1번 · 한 음").arg(key));
    f.session.setMode("scale");
    QTest::qWait(400);
    REQUIRE(head->moduleText().endsWith(QStringLiteral("· 스케일")));
    saveShot(shell, QStringLiteral("rhythm-scale.png"));
    std::filesystem::remove_all(f.userDir / "rhythms");
}
