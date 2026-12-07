// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// The help window (user 2026-12-07 "사진 + 설명", mockup routine-help.html): one window, a topic per "?", the
// example drawn on a board, a photo only when its file exists, related topics as links.
#include "core/routine/definition.h"
#include "core/routine/state.h"
#include "generated/settingkeys.h"
#include "ui/fretboard/fretboardview.h"
#include "ui/routine/helpwindow.h"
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
    std::filesystem::path userDir = std::filesystem::temp_directory_path() / "copycoach-tests" / "helpwindow";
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

QToolButton *relatedLink(const HelpWindow &window, const QString &id)
{
    for (QToolButton *button : window.findChildren<QToolButton *>()) {
        if (button->accessibleName() == QStringLiteral("관련 %1").arg(id)) {
            return button;
        }
    }
    return nullptr;
}

} // namespace

TEST_CASE("help window: a module topic shows its text, its example on the board and its related topics")
{
    const Fixture f;
    HelpWindow window(f.theme, f.settings, f.session, f.photoDir);
    REQUIRE(window.showTopic("02"));
    window.show();
    QTest::qWait(20);
    REQUIRE(window.topic().title == QStringLiteral("쉘 보이싱: 3도와 7도만"));
    REQUIRE(window.topic().crumb == QStringLiteral("쉘 + 드롭 2"));
    REQUIRE(window.topic().paragraphs.size() == 2); // the module's line and its mode's
    REQUIRE(window.topic().paragraphs.first() == moduleHelp("02"));
    QStringList shownParagraphs; // the window actually paints them (not just holds the data)
    for (QLabel *label : window.findChildren<QLabel *>()) {
        if (label->wordWrap() && label->isVisibleTo(&window) && !label->text().isEmpty()) {
            shownParagraphs.push_back(label->text());
        }
    }
    REQUIRE(shownParagraphs.contains(moduleHelp("02")));
    // the example: Dm7 solid, G7 faint, both named under the board
    REQUIRE(window.exampleSlots().size() == 2);
    REQUIRE(window.exampleSlots()[0].name == QStringLiteral("Dm7"));
    REQUIRE(window.exampleSlots()[1].name == QStringLiteral("G7"));
    REQUIRE(window.board()->isVisibleTo(&window));
    const FretboardScene &scene = window.board()->scene();
    REQUIRE(scene.names.size() == 2);
    REQUIRE(scene.dots.size() == 6);
    int faint = 0;
    for (const FretDot &dot : scene.dots) {
        faint += dot.faint ? 1 : 0;
    }
    REQUIRE(faint == 3);
    REQUIRE(window.listenButton()->isVisibleTo(&window));
    REQUIRE(window.boardButton()->isVisibleTo(&window));
    REQUIRE(window.photo()->isHidden()); // no data/help/02.png
    QSignalSpy listen(&window, &HelpWindow::listenRequested);
    window.listenButton()->click();
    REQUIRE(listen.count() == 1);
    // a related link opens that topic in the same window; drop 2 hides the roots
    REQUIRE(relatedLink(window, QStringLiteral("drop2")) != nullptr);
    relatedLink(window, QStringLiteral("drop2"))->click();
    REQUIRE(window.topicId() == "drop2");
    REQUIRE(window.topic().example->rootHidden);
    for (const FretDot &dot : window.board()->scene().dots) {
        REQUIRE(dot.label != QStringLiteral("R"));
    }
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    REQUIRE(window.showTopic("02"));
    REQUIRE(window.grab().save(shots.filePath(QStringLiteral("help-window.png"))));
}

TEST_CASE("help window: a display topic has no board, a photo file adds the photo row, unknown ids are refused")
{
    const Fixture f;
    HelpWindow window(f.theme, f.settings, f.session, f.photoDir);
    REQUIRE(window.showTopic("label"));
    window.show();
    QTest::qWait(20);
    REQUIRE_FALSE(window.board()->isVisibleTo(&window));
    REQUIRE_FALSE(window.listenButton()->isVisibleTo(&window));
    REQUIRE(window.exampleSlots().empty());
    REQUIRE_FALSE(window.showTopic("no-such-topic"));
    REQUIRE(window.topicId() == "label"); // unchanged
    // a scale topic: the run of 21 notes, one slot, no names
    REQUIRE(window.showTopic("diagonal"));
    REQUIRE(window.exampleSlots().size() == 1);
    REQUIRE(window.board()->scene().dots.size() == 21);
    REQUIRE(window.board()->scene().names.empty());
    // the photo row appears only with a file
    QPixmap photo(40, 30);
    photo.fill(Qt::gray);
    REQUIRE(photo.save(QString::fromStdWString((f.photoDir / "vertical.png").wstring())));
    REQUIRE(window.showTopic("vertical"));
    REQUIRE_FALSE(window.photo()->isHidden());
    REQUIRE_FALSE(window.photo()->pixmap().isNull());
    REQUIRE(window.showTopic("horizontal"));
    REQUIRE(window.photo()->isHidden());
}
