// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QString>

#include <string>

class QToolButton;
class QWidget;

// Short help for the routine (user 2026-11-27: "?" next to each option; since 2026-12-06 the module text is
// behind the "?" next to its name in 오늘 할 것). The wording condenses routine-spec.md sections 2 to 4 and the
// lecture excerpts in routine-tips.md; nothing here is a rule of its own. Tone: docs/ui/writing.md (7차
// 2026-12-06: the user's own sentences as the reference, short and factual).
namespace cc::ui
{

class Theme;

/// Two or three sentences for a mode option name ("order", "cycle", ...); empty for an unknown name.
[[nodiscard]] QString optionHelp(const std::string &name);
/// One line for a module id ("01".."03") or a mode id ("diatonic-loop", ...); empty when unknown.
[[nodiscard]] QString moduleHelp(const std::string &moduleId);
[[nodiscard]] QString modeHelp(const std::string &modeId);
/// The first sentence of a help text (up to the first "다."), for the one line that stays on screen.
[[nodiscard]] QString firstSentence(const QString &text);

/// A flat help-icon button; clicking it shows `text` in a balloon under the button (QWhatsThis: no dialog, any
/// click closes it). The text is the button's "helpText" property, so a caller may replace it later.
[[nodiscard]] QToolButton *helpButton(const QString &subject, const QString &text, const Theme &theme, QWidget *parent);
/// Replaces the balloon text of a helpButton.
void setHelpText(QToolButton *button, const QString &text);

} // namespace cc::ui
