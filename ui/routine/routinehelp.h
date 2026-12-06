// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QString>

#include <string>

class QToolButton;
class QWidget;

// Short help for the routine (user 2026-11-27: "?" next to each option; since 2026-12-06 the module text is
// behind the "?" next to its name in 오늘 할 것). The wording condenses routine-spec.md sections 2 to 4 and the
// lecture excerpts in routine-tips.md; nothing here is a rule of its own. Tone: docs/ui/writing.md rules 10-12
// (9차 2026-12-06: plain explanatory "~합니다" with an example in parentheses and guitarists' words such as
// 쉘·가이드톤·보이싱·줄세트·자리바꿈; no metaphors, no spoken shortenings. The mail-style "~ 시 ~합니다" of rule 12
// is for settings notes only — user: "당연히 모든 문체를 그렇게 하면 안 되지").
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
