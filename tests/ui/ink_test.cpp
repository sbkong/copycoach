// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// bindInk: a widget colour set from a token follows a theme switch at runtime (user 2026-12-06: labels with a
// fixed palette kept the light ink on the dark board after 보기 › 다크 테마).
#include "ui/theme/ink.h"
#include "ui/theme/theme.h"

#include <catch2/catch_test_macros.hpp>

#include <QLabel>
#include <filesystem>

using namespace cc;
using namespace cc::ui;

namespace
{

std::filesystem::path themePath(const char *name)
{
    return std::filesystem::path(CC_DATA_DIR) / "ui" / name;
}

} // namespace

TEST_CASE("ink: a bound label follows the theme from light to dark and a rebind swaps the token")
{
    Theme theme;
    REQUIRE(theme.load(themePath("theme-light.json")));
    QLabel label;
    bindInk(&label, QPalette::WindowText, theme::Token::ContentColorSecondary, theme);
    const QColor light = theme.color(theme::Token::ContentColorSecondary);
    REQUIRE(label.palette().color(QPalette::WindowText) == light);

    REQUIRE(theme.load(themePath("theme-dark.json")));
    const QColor dark = theme.color(theme::Token::ContentColorSecondary);
    REQUIRE(dark != light);
    REQUIRE(label.palette().color(QPalette::WindowText) == dark);

    bindInk(&label, QPalette::WindowText, theme::Token::ContentColorDefault, theme);
    REQUIRE(label.palette().color(QPalette::WindowText) == theme.color(theme::Token::ContentColorDefault));
    REQUIRE(theme.load(themePath("theme-light.json")));
    REQUIRE(label.palette().color(QPalette::WindowText) == theme.color(theme::Token::ContentColorDefault));
}
