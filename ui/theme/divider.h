// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

class QWidget;

// A one-pixel rule in border-color-emphasis (user 2026-11-29, 흐름 2: the fretboard, the keyboard and the
// score strip are told apart by lines, not by boxes; 2026-12-03 선 2: every rule runs edge to edge in this
// one colour, the toolbar and status bar edges included). Painted through the palette.
namespace cc::ui
{

class Theme;

[[nodiscard]] QWidget *makeDivider(const Theme &theme, QWidget *parent);

} // namespace cc::ui
