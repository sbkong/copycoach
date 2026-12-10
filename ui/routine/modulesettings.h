// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

// practice.timer-minutes and practice.module-enabled hold one value per module, keyed by module id
// ({"01": 10, "05": 5}; docs/features/rudiment.md section 9-2), so a new module does not shift the others. Settings
// files from before 2026-12-10 hold positional arrays of three; those are read as they were, and the next write
// stores the object. `module` is the 0-based place in the routine (routine::moduleIds).
namespace cc::ui
{

class Settings;

[[nodiscard]] int moduleMinutes(const Settings &settings, int module);
[[nodiscard]] bool moduleEnabled(const Settings &settings, int module);
void setModuleMinutes(Settings &settings, int module, int minutes);
void setModuleEnabled(Settings &settings, int module, bool enabled);

} // namespace cc::ui
