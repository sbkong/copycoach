// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QString>
#include <QStringList>

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

class QToolButton;
class QWidget;

// Short help for the routine (user 2026-11-27: "?" next to each option; since 2026-12-06 the module text is
// behind the "?" next to its name in 오늘 할 것; since 2026-12-07 every "?" opens the help overlay, HelpOverlay,
// which adds the topic's example drawn on a board, a photo when there is one, and the related topics). The wording
// condenses routine-spec.md sections 2 to 4 and the lecture excerpts in routine-tips.md; nothing here is a rule of its
// own. Tone: docs/ui/writing.md rules 10-12 (9차 2026-12-06: plain explanatory "~합니다" with an example in parentheses
// and guitarists' words such as 쉘·가이드톤·보이싱·줄세트·자리바꿈; no metaphors, no spoken shortenings. The mail-style
// "~ 시 ~합니다" of rule 12 is for settings notes only — user: "당연히 모든 문체를 그렇게 하면 안 되지").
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

/// The example a topic draws (user 2026-12-07): a module, a mode and its options; the slots of that run, in the
/// session's current key, from firstSlot on: the first one solid, the next ones faint with their names.
struct HelpExample {
    std::string moduleId;
    std::string modeId;
    std::map<std::string, std::string> options;
    int firstSlot = 0;
    int slotCount = 1;
    bool rootHidden = false; // drop 2: the shell without its root
};

struct HelpTopic {
    std::string id;
    QString crumb; // "쉘 + 드롭 2 › 다이어토닉 루프"
    QString title; // "쉘 보이싱: 3도와 7도만" (the part before the colon names it in links)
    QStringList paragraphs;
    std::optional<HelpExample> example;
    std::vector<std::string> related; // topic ids
};

/// The topic behind a "?": a module, mode, option or display id, or "memo"; nullopt when unknown.
[[nodiscard]] std::optional<HelpTopic> helpTopic(const std::string &id);

using HelpOpener = std::function<void(const std::string &topic)>;
/// A flat help-icon button for a topic; a click calls `open(topic)` (the shell shows the help window). The
/// topic's first paragraph is the button's "helpText" property and the id its "helpTopic", for tests and for
/// setHelpTopic.
[[nodiscard]] QToolButton *
helpButton(const QString &subject, const std::string &topic, const Theme &theme, QWidget *parent, HelpOpener open);
/// Points a helpButton at another topic (the mode group's "?" follows the mode).
void setHelpTopic(QToolButton *button, const std::string &topic);

} // namespace cc::ui
