// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/notelabel.h"

#include "generated/settingkeys.h"
#include "ui/shell/settings.h"

namespace cc::ui
{

namespace
{

setting::Key customKeyFor(const SlotNote &note)
{
    if (note.isRoot) {
        return setting::Key::ViewFretboardLabelRoot;
    }
    return note.kind == DotKind::Upper ? setting::Key::ViewFretboardLabelUpper : setting::Key::ViewFretboardLabelShell;
}

} // namespace

QString noteLabel(const SlotNote &note, const Settings &settings)
{
    const QString mode = settings.stringValue(setting::Key::ViewFretboardLabel);
    const QString rule = mode == QStringLiteral("custom") ? settings.stringValue(customKeyFor(note)) : mode;
    return rule == QStringLiteral("name") ? note.noteName : note.degreeLabel;
}

} // namespace cc::ui
