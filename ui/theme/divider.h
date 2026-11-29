// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

class QWidget;

// A one-pixel rule in the theme's border colour (user 2026-11-29, 흐름 2: the fretboard, the keyboard and
// the score strip are told apart by lines, not by boxes). Painted through the palette, so it follows the theme.
namespace cc::ui
{

class Theme;

[[nodiscard]] QWidget *makeDivider(const Theme &theme, QWidget *parent);

} // namespace cc::ui
