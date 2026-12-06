// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QList>

class QWidget;

// A one-pixel rule in border-color-emphasis (user 2026-11-29, 흐름 2: the fretboard, the keyboard and the
// score strip are told apart by lines, not by boxes; 2026-12-03 선 2: every rule runs edge to edge in this
// one colour, the toolbar and status bar edges included). Painted through the palette.
namespace cc::ui
{

class Theme;

[[nodiscard]] QWidget *makeDivider(const Theme &theme, QWidget *parent);
/// The 2 px rule under a section title (routine-chalk.html .sec .sh, user 2026-12-06 "제목 아래 실선").
[[nodiscard]] QWidget *makeTitleRule(const Theme &theme, QWidget *parent);
/// The 1.5 px dashed line between list items and under a journal field (routine-chalk.html .todo .it, .jl .v).
[[nodiscard]] QWidget *makeDashedRule(const Theme &theme, QWidget *parent);
/// Dash and gap of every dashed line, in pen widths (3 px each at 1.5 px; the mockup's CSS dashed).
[[nodiscard]] const QList<qreal> &dashedPattern();

} // namespace cc::ui
