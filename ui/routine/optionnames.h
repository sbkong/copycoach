// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/theory/pitch.h"

#include <QString>

#include <string>
#include <string_view>

// The Korean words for a mode option and its values (routines/default.json keeps machine values). Shared by
// the inspector and the 루틴 편집 dialog (2026-12-06).
namespace cc::ui
{

/// "5도권", "도리안", "상행" ... for a value; the value itself when it has no word.
[[nodiscard]] QString optionLabel(const std::string &name, const std::string &value);
/// "순서", "선법", "사이클" ... for an option name.
[[nodiscard]] QString optionTitle(const std::string &name);
/// A key as the screen shows it: "B♭", not "Bb" (user review table 2026-12-07). The data files, the stats and
/// the chord symbols keep theory::flatName.
[[nodiscard]] QString keyLabel(theory::PitchClass pitchClass);
[[nodiscard]] QString keyLabel(std::string_view flatName);
/// A chord symbol as a chart prints it: theory::displayChordSymbol as a QString ("B♭m7♭5").
[[nodiscard]] QString chordLabel(std::string_view symbol);

} // namespace cc::ui
