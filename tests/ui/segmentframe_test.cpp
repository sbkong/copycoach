// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// The segmented control's sliding selection (user 2026-12-03 "애플 프로그램처럼 스르륵").
#include "ui/theme/segmentframe.h"
#include "ui/theme/theme.h"

#include <catch2/catch_test_macros.hpp>

#include <QTest>
#include <QToolButton>
#include <filesystem>

using namespace cc;
using namespace cc::ui;

namespace
{

QRectF pillOf(const QToolButton *button)
{
    return QRectF(button->geometry()).adjusted(0.5, 0.5, -0.5, -0.5);
}

} // namespace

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

TEST_CASE("segment frame: a dragged pill lands where its momentum points, a short slow drag falls back")
{
    Theme theme;
    REQUIRE(theme.load(std::filesystem::path(CC_DATA_DIR) / "ui" / "theme-dark.json"));
    SegmentFrame frame(theme);
    QToolButton *first = frame.addButton(QStringLiteral("Arp"), QStringLiteral("Arp"));
    frame.addButton(QStringLiteral("Chord"), QStringLiteral("Chord"));
    const QToolButton *last = frame.addButton(QStringLiteral("Free"), QStringLiteral("Free"));
    for (QToolButton *button : frame.buttons()) {
        button->setMinimumWidth(80); // centres 80 px apart: the midpoint to the next button is 40 px out
    }
    first->setChecked(true);
    frame.show();
    QTest::qWait(20);
    const int duration = theme.motion(theme::Motion::DurationNormal); // a drag lands with the spring
    const QPoint start = first->rect().center();

    // Slow and short: 12 px over 400 ms, let go before the midpoint and almost still -> back to Arp.
    QTest::mousePress(first, Qt::LeftButton, {}, start);
    QTest::qWait(200); // explicit waits: the frame clocks the pointer itself
    QTest::mouseMove(first, start + QPoint(6, 0));
    QTest::qWait(200);
    QTest::mouseMove(first, start + QPoint(12, 0));
    REQUIRE(frame.highlightRect() == pillOf(first).translated(12, 0)); // the pill follows the pointer
    QTest::mouseRelease(first, Qt::LeftButton, {}, start + QPoint(12, 0));
    QTest::qWait(duration + 100);
    REQUIRE(first->isChecked());
    REQUIRE(frame.highlightRect() == pillOf(first));

    // Fast, then held still before letting go: the momentum is spent, so 30 px (short of the midpoint) falls back.
    QTest::mousePress(first, Qt::LeftButton, {}, start);
    QTest::qWait(5);
    QTest::mouseMove(first, start + QPoint(15, 0));
    QTest::qWait(5);
    QTest::mouseMove(first, start + QPoint(30, 0));
    QTest::qWait(200);
    QTest::mouseRelease(first, Qt::LeftButton, {}, start + QPoint(30, 0));
    QTest::qWait(duration + 100);
    REQUIRE(first->isChecked());

    // A flick: 30 px in 10 ms (3 px/ms x 99 ms = 297 px on) projects past the last button: all the way to Free.
    QTest::mousePress(first, Qt::LeftButton, {}, start);
    QTest::qWait(5);
    QTest::mouseMove(first, start + QPoint(15, 0));
    QTest::qWait(5);
    QTest::mouseMove(first, start + QPoint(30, 0));
    QTest::mouseRelease(first, Qt::LeftButton, {}, start + QPoint(30, 0));
    QTest::qWait(duration + 100);
    REQUIRE(last->isChecked());
    REQUIRE_FALSE(first->isChecked());
    REQUIRE(frame.highlightRect() == pillOf(last));
}
