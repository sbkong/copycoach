// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// The segmented control's sliding selection (user 2026-12-03 "애플 프로그램처럼 스르륵").
#include "ui/theme/segmentframe.h"
#include "ui/theme/theme.h"

#include <catch2/catch_test_macros.hpp>

#include <QTest>
#include <QToolButton>
#include <filesystem>
#include <vector>

using namespace cc;
using namespace cc::ui;

namespace
{

QRectF pillOf(const QToolButton *button)
{
    return QRectF(button->geometry()).adjusted(0.5, 0.5, -0.5, -0.5);
}

} // namespace

TEST_CASE("segment frame: with a maximum of two checks the oldest gives way and the order is kept")
{
    Theme theme;
    REQUIRE(theme.load(std::filesystem::path(CC_DATA_DIR) / "ui" / "theme-dark.json"));
    SegmentFrame frame(theme);
    frame.setMaxChecked(2);
    QToolButton *a = frame.addButton(QStringLiteral("A"), QStringLiteral("A"));
    QToolButton *b = frame.addButton(QStringLiteral("B"), QStringLiteral("B"));
    QToolButton *c = frame.addButton(QStringLiteral("C"), QStringLiteral("C"));
    frame.show();
    QTest::qWait(20);
    a->setChecked(true);
    b->setChecked(true);
    REQUIRE(frame.checkedButtons() == std::vector<QToolButton *>{a, b});
    c->setChecked(true);
    REQUIRE_FALSE(a->isChecked());
    REQUIRE(frame.checkedButtons() == std::vector<QToolButton *>{b, c});
    b->setChecked(false);
    REQUIRE(frame.checkedButtons() == std::vector<QToolButton *>{c});
    REQUIRE_FALSE(frame.highlightRect().isValid()); // no sliding pill in this mode
}

TEST_CASE("segment frame: the selection pill sits under the checked button and slides to the next one")
{
    Theme theme;
    REQUIRE(theme.load(std::filesystem::path(CC_DATA_DIR) / "ui" / "theme-dark.json"));
    SegmentFrame frame(theme);
    QToolButton *first = frame.addButton(QStringLiteral("Arp"), QStringLiteral("Arp"));
    frame.addButton(QStringLiteral("Chord"), QStringLiteral("Chord"));
    QToolButton *last = frame.addButton(QStringLiteral("Free"), QStringLiteral("Free"));
    REQUIRE_FALSE(frame.highlightRect().isValid()); // nothing checked, nothing drawn
    first->setChecked(true); // before the frame has a geometry: a snap, never a slide from nowhere
    frame.show();
    QTest::qWait(20);
    REQUIRE(frame.highlightRect() == pillOf(first));
    frame.repaint(); // the painted rect is where a slide starts
    last->setChecked(true);
    const int duration = theme.motion(theme::Motion::DurationFast);
    REQUIRE(frame.highlightRect() == pillOf(first)); // in flight: still at the old button, not yet at the new one
    QTest::qWait(duration + 100);
    REQUIRE(frame.highlightRect() == pillOf(last));
    REQUIRE(last->isChecked());
    REQUIRE_FALSE(first->isChecked());
}

TEST_CASE("segment frame: a dragged pill springs to the nearest button, short of the midpoint it falls back")
{
    Theme theme;
    REQUIRE(theme.load(std::filesystem::path(CC_DATA_DIR) / "ui" / "theme-dark.json"));
    SegmentFrame frame(theme);
    QToolButton *first = frame.addButton(QStringLiteral("Arp"), QStringLiteral("Arp"));
    frame.addButton(QStringLiteral("Chord"), QStringLiteral("Chord"));
    const QToolButton *last = frame.addButton(QStringLiteral("Free"), QStringLiteral("Free"));
    for (QToolButton *button : frame.buttons()) {
        button->setMinimumWidth(80); // plus the oval's reach between them: the midpoint is pitch / 2 out
    }
    first->setChecked(true);
    frame.show();
    QTest::qWait(20);
    const int duration = theme.motion(theme::Motion::DurationNormal); // a drag lands with the spring
    const QPoint start = first->rect().center();
    const int pitch = frame.buttons()[1]->geometry().center().x() - first->geometry().center().x();
    REQUIRE(pitch > 60);

    // Fast but short of the midpoint: 30 px in 10 ms, let go -> back to Arp (no momentum, user 2026-12-04).
    QTest::mousePress(first, Qt::LeftButton, {}, start);
    QTest::qWait(5);
    QTest::mouseMove(first, start + QPoint(15, 0));
    QTest::qWait(5);
    QTest::mouseMove(first, start + QPoint(30, 0));
    REQUIRE(frame.highlightRect() == pillOf(first).translated(30, 0)); // the pill follows the pointer
    QTest::mouseRelease(first, Qt::LeftButton, {}, start + QPoint(30, 0));
    QTest::qWait(duration + 100);
    REQUIRE(first->isChecked());
    REQUIRE(frame.highlightRect() == pillOf(first));

    // Past the midpoint to the last button (two segments on): the pill goes to Free.
    const QPoint far = start + QPoint((2 * pitch) - 20, 0);
    QTest::mousePress(first, Qt::LeftButton, {}, start);
    QTest::qWait(5);
    QTest::mouseMove(first, start + QPoint(pitch, 0));
    QTest::qWait(5);
    QTest::mouseMove(first, far);
    QTest::mouseRelease(first, Qt::LeftButton, {}, far);
    QTest::qWait(duration + 100);
    REQUIRE(last->isChecked());
    REQUIRE_FALSE(first->isChecked());
    REQUIRE(frame.highlightRect() == pillOf(last));
}

TEST_CASE("segment frame: a faded button reads in the secondary ink and the oval reaches past the button")
{
    // User 2026-12-05 (N 칠판): the keys that are not today's are lighter; the chosen one is circled, not filled.
    Theme theme;
    REQUIRE(theme.load(std::filesystem::path(CC_DATA_DIR) / "ui" / "theme-dark.json"));
    SegmentFrame frame(theme);
    const QToolButton *strong = frame.addButton(QStringLiteral("G♭"), QStringLiteral("G♭"));
    QToolButton *faded = frame.addButton(QStringLiteral("C"), QStringLiteral("C"));
    frame.setAlwaysStrong(strong);
    frame.setFaded(faded);
    REQUIRE(faded->palette().color(QPalette::ButtonText) == theme.color(theme::Token::ContentColorSecondary));
    REQUIRE(strong->palette().color(QPalette::ButtonText) != theme.color(theme::Token::ContentColorSecondary));
    REQUIRE(frame.ovalReach() == theme.spacing(theme::Spacing::Control));
    frame.show();
    QTest::qWait(20);
    REQUIRE(faded->geometry().left() >= frame.ovalReach()); // room for the oval's reach at the frame's edge
    REQUIRE(faded->geometry().left() - strong->geometry().right() >= 2 * frame.ovalReach());
}
