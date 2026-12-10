// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <cstdint>

// The direction a pick meets the string (docs/features/rudiment.md). A beat carries one so the score can print
// the down/up signs; None = not said.
namespace cc::theory
{

enum class PickStroke : std::uint8_t {
    None,
    Down,
    Up,
};

constexpr PickStroke opposite(PickStroke stroke)
{
    if (stroke == PickStroke::None) {
        return PickStroke::None;
    }
    return stroke == PickStroke::Down ? PickStroke::Up : PickStroke::Down;
}

} // namespace cc::theory
