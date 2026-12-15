// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/error.h"
#include "core/model/duration.h"
#include "core/theory/pitch.h"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

// routine-state.json in the app data folder (routine.md section 4, routine-spec.md section 2.9): what the user last
// had selected. Not a project file; sounds and tempo live here for the routine workspace.
namespace cc::routine
{

struct RoutineState { // NOLINT(bugprone-exception-escape) plain aggregate; string members may allocate
    int schemaVersion = 1;
    std::string moduleId = "01";
    std::string modeId = "diagonal";
    std::map<std::string, std::string> options; // option name -> chosen value
    // mode id -> the options last used there, so coming back to a mode finds them again (user 2026-11-28: drop 2
    // switched itself off whenever another module was visited). `options` is the current mode's copy.
    std::map<std::string, std::map<std::string, std::string>> modeOptions;
    std::vector<theory::PitchClass> keys; // practise keys (multi-select), at least one
    theory::PitchClass currentKey = 0;
    // 오늘 조정 (user 2026-12-06): the local day ("2026-12-06") this state was adjusted or planned for; on
    // another day the app puts the weekday plan back. The mode last chosen per module, and module 01's scale
    // mode per key (the first key pairs with the first mode), empty = one mode for every key.
    std::string day;
    std::map<std::string, std::string> moduleModes;
    std::map<theory::PitchClass, std::string> scaleModeByKey;
    std::string lickId; // module 06: the lick last practised (lick.md section 4); empty = none
    std::string rhythmId; // module 07: the rhythm pattern last practised (rhythm.md); empty = none
    double tempoBpm = 60.0;
    model::TimeSignature timeSig{4, 4};
    std::string metronomeSound = "click";
    std::string guitarSound = "guitar-jazz";
    std::string pianoSound = "piano-grand";
};

constexpr int routineStateSchemaVersion = 1;

Result<RoutineState> loadRoutineState(const std::filesystem::path &path);
Result<void> saveRoutineState(const std::filesystem::path &path, const RoutineState &state);

} // namespace cc::routine
