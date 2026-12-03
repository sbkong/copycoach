// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

// Whether the OS wants client-area animations (Windows Settings > Accessibility > Visual effects > Animation
// effects). Off means every motion in the app snaps (KDE HIG 2.5 "Globally disable animations and verify that
// all animated UI elements either transition instantly"); elsewhere animations stay on.
namespace cc::ui
{

[[nodiscard]] bool systemAnimationsEnabled();

} // namespace cc::ui
