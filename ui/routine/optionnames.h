// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QString>

#include <string>

// The Korean words for a mode option and its values (routines/default.json keeps machine values). Shared by
// the inspector and the 오늘 조정 dialog (2026-12-06).
namespace cc::ui
{

/// "5도권", "도리안", "상행" ... for a value; the value itself when it has no word.
[[nodiscard]] QString optionLabel(const std::string &name, const std::string &value);
/// "순서", "선법", "사이클" ... for an option name.
[[nodiscard]] QString optionTitle(const std::string &name);

} // namespace cc::ui
