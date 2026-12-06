// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "ui/routine/slotbuilder.h"

#include <QString>

// What a dot says (view.fretboard-label): 도수 (R, 3, 7), 음이름 (C, E, B), or 사용자 (user 2026-12-05, request
// 11): the root, the shell tones 3·5·7 and the upper notes each choose one, in view.fretboard-label-{root,
// shell, upper}. Shared by the fretboard, the keyboard and the chord balloon so they never disagree.
namespace cc::ui
{

class Settings;

[[nodiscard]] QString noteLabel(const SlotNote &note, const Settings &settings);

} // namespace cc::ui
