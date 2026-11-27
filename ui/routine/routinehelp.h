// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QString>

#include <string>

class QToolButton;
class QWidget;

// Short help for the routine (user 2026-11-27: "?" next to each option, one line under the module tree). The
// wording condenses routine-spec.md sections 2 to 4 and the lecture excerpts in routine-tips.md; nothing here
// is a rule of its own.
namespace cc::ui
{

class Theme;

/// Two or three sentences for a mode option name ("order", "cycle", ...); empty for an unknown name.
[[nodiscard]] QString optionHelp(const std::string &name);
/// One line for a module id ("01".."04") or a mode id ("diatonic-loop", ...); empty when unknown.
[[nodiscard]] QString moduleHelp(const std::string &moduleId);
[[nodiscard]] QString modeHelp(const std::string &modeId);

/// A flat help-icon button; clicking it shows `text` in a balloon under the button (QWhatsThis: no dialog, any
/// click closes it).
[[nodiscard]] QToolButton *helpButton(const QString &subject, const QString &text, const Theme &theme, QWidget *parent);

} // namespace cc::ui
