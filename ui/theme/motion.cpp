// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/theme/motion.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace cc::ui
{

bool systemAnimationsEnabled()
{
#ifdef _WIN32
    BOOL enabled = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0) == FALSE) {
        return true; // no answer: keep the default rather than guess the user turned them off
    }
    return enabled != FALSE;
#else
    return true;
#endif
}

} // namespace cc::ui
