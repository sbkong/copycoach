// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "generated/tokens.h"

#include <QPalette>

class QWidget;

// A palette colour that follows the theme. An explicit widget palette does not follow QApplication::setPalette,
// so a label coloured at construction kept the light theme's dark ink after a switch to the dark theme and
// vanished (user 2026-12-06 "다크 테마 글씨가 안보여"). bindInk sets the role now and again on Theme::changed.
namespace cc::ui
{

class Theme;

/// Sets `role` of the widget's palette to the token's colour and keeps it so across theme changes. Calling it
/// again on the same widget replaces the role and token (one binding per widget).
void bindInk(QWidget *widget, QPalette::ColorRole role, theme::Token token, const Theme &theme);

} // namespace cc::ui
