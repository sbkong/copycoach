// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// The segmented control's sliding selection (user 2026-12-03 "애플 프로그램처럼 스르륵").
#include "ui/theme/motion.h"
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
    if (systemAnimationsEnabled()) { // in flight: still at the old button, not yet at the new one
        REQUIRE(frame.highlightRect() == pillOf(first));
    }
    QTest::qWait(duration + 100);
    REQUIRE(frame.highlightRect() == pillOf(last));
    REQUIRE(last->isChecked());
    REQUIRE_FALSE(first->isChecked());
}
