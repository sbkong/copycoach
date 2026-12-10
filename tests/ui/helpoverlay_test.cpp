// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// The help overlay (user 2026-12-07 "중앙 오버레이" + "지판을 여러 개로 나눠서 진행"; mockup routine-help-2.html): a
// popup card, a topic per "?", the example as a row of small chord diagrams (one board per chord), a photo only when
// its file exists, related topics as links.
#include "core/routine/definition.h"
#include "core/routine/state.h"
#include "generated/settingkeys.h"
#include "ui/routine/chorddiagram.h"
#include "ui/routine/helpoverlay.h"
#include "ui/routine/routinehelp.h"
#include "ui/routine/routinesession.h"
#include "ui/shell/apppaths.h"
#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <catch2/catch_test_macros.hpp>

#include <QCoreApplication>
#include <QDir>
#include <QLabel>
#include <QPixmap>
#include <QSignalSpy>
#include <QTest>
#include <QToolButton>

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
    std::filesystem::path userDir = std::filesystem::temp_directory_path() / "copycoach-tests" / "helpoverlay";
    std::filesystem::path photoDir = userDir / "help";
    AppPaths paths{std::filesystem::path(CC_DATA_DIR), std::filesystem::path(CC_SOUND_DIR), userDir};
    Settings settings{userDir};
    Theme theme;
    RoutineSession session{routine::builtInRoutineDefinition(), loopState()};

    Fixture()
    {
        std::filesystem::remove_all(photoDir);
        std::filesystem::create_directories(photoDir);
        REQUIRE(theme.load(paths.theme(false)));
    }
};

QToolButton *relatedLink(const HelpOverlay &overlay, const QString &id)
{
    for (QToolButton *button : overlay.findChildren<QToolButton *>()) {
        if (button->accessibleName() == QStringLiteral("관련 %1").arg(id)) {
            return button;
        }
    }
    return nullptr;
}

} // namespace

TEST_CASE("help overlay: a chord module shows one small diagram per chord of the progression")
{
    const Fixture f;
    HelpOverlay overlay(f.theme, f.settings, f.session, f.photoDir);
    REQUIRE(overlay.showTopic("02"));
    REQUIRE(overlay.topic().title == QStringLiteral("쉘 보이싱: 3도와 7도만"));
    REQUIRE(overlay.topic().crumb == QStringLiteral("쉘 + 드롭 2"));
    REQUIRE(overlay.topic().paragraphs.size() == 2); // the module's line and its mode's
    // the example: Dm7 and G7, one diagram each, three dots in each (3rd, 7th, root)
    REQUIRE(overlay.exampleSlots().size() == 2);
    REQUIRE(overlay.exampleSlots()[0].name == QStringLiteral("Dm7"));
    REQUIRE(overlay.diagrams().size() == 2);
    REQUIRE(overlay.diagrams()[0]->dots().size() == 3);
    REQUIRE(overlay.diagrams()[1]->dots().size() == 3);
    // each board is cropped to a few frets, not the whole neck
    REQUIRE(overlay.diagrams()[0]->lastFret() - overlay.diagrams()[0]->firstFret() <= 5);
    REQUIRE(overlay.listenButton()->isVisibleTo(&overlay));
    REQUIRE(overlay.photo()->isHidden()); // no data/help/02.png
    QSignalSpy listen(&overlay, &HelpOverlay::listenRequested);
    overlay.listenButton()->click();
    REQUIRE(listen.count() == 1);
    // a related link opens that topic in place; drop 2 hides the roots, so no "R" dot
    REQUIRE(relatedLink(overlay, QStringLiteral("drop2")) != nullptr);
    relatedLink(overlay, QStringLiteral("drop2"))->click();
    REQUIRE(overlay.topicId() == "drop2");
    REQUIRE(overlay.topic().example->rootHidden);
    for (const ChordDiagram *diagram : overlay.diagrams()) {
        for (const DiagramDot &dot : diagram->dots()) {
            REQUIRE(dot.label != QStringLiteral("R"));
        }
    }
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    REQUIRE(overlay.showTopic("02"));
    overlay.popUpOver(nullptr); // activate the layout so the grab is a real render (offscreen: no popup grab)
    QTest::qWait(20);
    // The diagram keeps its full height so the card cannot clip the low strings and the fret-number row (user
    // 2026-12-08: the numbers were covered). Offscreen clamps the popup itself, so grow it before grabbing.
    REQUIRE_FALSE(overlay.diagrams().empty());
    REQUIRE(overlay.diagrams().front()->height() == overlay.diagrams().front()->sizeHint().height());
    overlay.resize(overlay.sizeHint()); // its true content size (offscreen clamps the popup otherwise)
    QTest::qWait(10);
    REQUIRE(overlay.grab().save(shots.filePath(QStringLiteral("help-overlay.png"))));
    overlay.hide();
}

TEST_CASE(
    "help overlay: a scale is one board, a display topic has none, a photo file adds the photo, unknown ids refused")
{
    const Fixture f;
    HelpOverlay overlay(f.theme, f.settings, f.session, f.photoDir);
    // a scale form: one diagram with the run's notes
    REQUIRE(overlay.showTopic("diagonal"));
    REQUIRE(overlay.diagrams().size() == 1);
    REQUIRE(overlay.diagrams().front()->dots().size() == 21);
    // a display topic: no diagram, no listen
    REQUIRE(overlay.showTopic("label"));
    REQUIRE(overlay.diagrams().empty());
    REQUIRE_FALSE(overlay.listenButton()->isVisibleTo(&overlay));
    REQUIRE(overlay.exampleSlots().empty());
    REQUIRE_FALSE(overlay.showTopic("no-such-topic"));
    REQUIRE(overlay.topicId() == "label"); // unchanged
    // the photo row appears only with a file
    QPixmap photo(40, 30);
    photo.fill(Qt::gray);
    REQUIRE(photo.save(QString::fromStdWString((f.photoDir / "vertical.png").wstring())));
    REQUIRE(overlay.showTopic("vertical"));
    REQUIRE_FALSE(overlay.photo()->isHidden());
    REQUIRE_FALSE(overlay.photo()->pixmap().isNull());
    REQUIRE(overlay.showTopic("horizontal"));
    REQUIRE(overlay.photo()->isHidden());
}

TEST_CASE("help overlay: every rudiment topic opens with its text and draws its example")
{
    // docs/features/rudiment.md sections 3 and 15: the module, its three modes and their options.
    Fixture f;
    HelpOverlay overlay(f.theme, f.settings, f.session, f.photoDir);
    for (const char *id : {"05",
                           "two-string",
                           "three-string",
                           "pedal-tone",
                           "pair",
                           "notes",
                           "notes_high",
                           "way",
                           "start",
                           "set",
                           "roll",
                           "hold",
                           "moves"}) {
        INFO(id);
        REQUIRE(overlay.showTopic(id));
        REQUIRE_FALSE(overlay.topic().paragraphs.isEmpty());
        REQUIRE(overlay.topic().example.has_value());
        REQUIRE_FALSE(overlay.diagrams().empty());
        REQUIRE_FALSE(overlay.diagrams().front()->dots().empty());
        for (const std::string &related : overlay.topic().related) {
            INFO(related);
            REQUIRE(helpTopic(related).has_value()); // no dead link
        }
    }
    REQUIRE(overlay.showTopic("pedal-tone"));
    overlay.popUpOver(nullptr);
    QTest::qWait(20);
    overlay.resize(overlay.sizeHint());
    QTest::qWait(10);
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    REQUIRE(overlay.grab().save(shots.filePath(QStringLiteral("help-rudiment.png"))));
    overlay.hide();
}
