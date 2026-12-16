// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// routines/default.json and routine-state.json: loading, validation, atomic save (states.md section 5).
#include "core/io/jsonfile.h"
#include "core/routine/definition.h"
#include "core/routine/state.h"

#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace cc;
using namespace cc::routine;

namespace
{

std::filesystem::path tempDir()
{
    const auto dir = std::filesystem::temp_directory_path() / "copycoach-tests";
    std::filesystem::create_directories(dir);
    return dir;
}

void writeText(const std::filesystem::path &path, const std::string &text)
{
    std::ofstream out(path, std::ios::binary);
    out << text;
}

} // namespace

TEST_CASE("definition: data/routines/default.json loads and equals the built-in fallback")
{
    const auto loaded = loadRoutineDefinition(std::filesystem::path(CC_DATA_DIR) / "routines" / "default.json");
    REQUIRE(loaded.has_value());
    const RoutineDefinition builtIn = builtInRoutineDefinition();
    REQUIRE(loaded->modules.size() == builtIn.modules.size());
    for (std::size_t i = 0; i < builtIn.modules.size(); ++i) {
        INFO("module " << builtIn.modules[i].id);
        REQUIRE(loaded->modules[i].id == builtIn.modules[i].id);
        REQUIRE(loaded->modules[i].defaultMinutes == builtIn.modules[i].defaultMinutes);
        REQUIRE(loaded->modules[i].modes.size() == builtIn.modules[i].modes.size());
        for (std::size_t m = 0; m < builtIn.modules[i].modes.size(); ++m) {
            REQUIRE(loaded->modules[i].modes[m].id == builtIn.modules[i].modes[m].id);
            REQUIRE(loaded->modules[i].modes[m].options == builtIn.modules[i].modes[m].options);
        }
    }
    for (std::size_t day = 0; day < 7; ++day) {
        REQUIRE(loaded->weekdayPlan[day].mode == builtIn.weekdayPlan[day].mode);
        REQUIRE(loaded->weekdayPlan[day].keys == builtIn.weekdayPlan[day].keys);
    }
    // Module 03 open mode offers both open cycles (routine-spec.md section 4.5).
    const ModeDefinition &open = builtIn.modules[2].modes[1];
    REQUIRE(open.id == "open");
    REQUIRE(open.options.at("cycle") == std::vector<std::string>{"2-7", "3-6"});
    // Module 05 is the fourth one: an id is not its place (rudiment.md section 9-1).
    REQUIRE(builtIn.modules.size() == moduleIds.size());
    REQUIRE(builtIn.modules[3].id == "05");
    REQUIRE(moduleIndexOf("05") == 3);
    REQUIRE(moduleIndexOf("04") == -1);
    REQUIRE(builtIn.modules[3].modes.front().options.at("pair").front() == "54");
    // two strings, three to six strings (2026-12-15), the three-string roll, the pedal (sections 15 and 17)
    REQUIRE(builtIn.modules[3].modes.size() == 4);
    REQUIRE(builtIn.modules[3].modes[1].id == "multi-string");
    REQUIRE(builtIn.modules[3].modes[1].options.at("span").size() == 10); // 4 + 3 + 2 + 1 runs of 3..6 strings
    REQUIRE(builtIn.modules[3].modes.front().options.at("pair").size() == 9); // five neighbours + four skips
    REQUIRE(builtIn.modules[3].modes.front().options.at("notes_high").front() == "same");
    // Module 06, the lick: one mode and no options (which lick is played is not a value list; lick.md section 4)
    REQUIRE(builtIn.modules[4].id == "06");
    REQUIRE(builtIn.modules[4].modes.size() == 1);
    REQUIRE(builtIn.modules[4].modes.front().options.empty());
    // Module 07, rhythm: the three ways a pattern gets its notes, each straight or swung (rhythm.md section 5)
    REQUIRE(builtIn.modules[5].id == "07");
    REQUIRE(builtIn.modules[5].modes.size() == 3);
    REQUIRE(builtIn.modules[5].modes.front().id == "one-note");
    REQUIRE(builtIn.modules[5].modes.front().options.at("feel").front() == "straight");
}

TEST_CASE("definition: broken files are reported as values, not crashes")
{
    const auto dir = tempDir();
    REQUIRE(loadRoutineDefinition(dir / "missing.json").error().code == ErrorCode::FileNotFound);

    writeText(dir / "newer.json", R"({"schema_version": 99, "modules": []})");
    REQUIRE(loadRoutineDefinition(dir / "newer.json").error().code == ErrorCode::SchemaTooNew);

    // "04" is the line module that left the app 2026-12-05: its id stays unused (rudiment.md section 9-1)
    writeText(dir / "badid.json", R"({"schema_version": 1, "modules": [{"id": "04", "modes": []}]})");
    const auto badId = loadRoutineDefinition(dir / "badid.json");
    REQUIRE(badId.error().code == ErrorCode::FileCorrupt);
    REQUIRE(badId.error().detail.contains("04"));

    writeText(dir / "badkeys.json", R"({"schema_version": 1, "modules": [{"id": "01", "modes": []}],
                                        "weekday_plan": {"mon": {"mode": 2, "keys": ["C", "H"]}}})");
    REQUIRE(loadRoutineDefinition(dir / "badkeys.json").error().code == ErrorCode::FileCorrupt);

    writeText(dir / "garbage.json", "{ not json");
    REQUIRE(loadRoutineDefinition(dir / "garbage.json").error().code == ErrorCode::FileCorrupt);

    writeText(dir / "nomodes.json", R"({"schema_version": 1, "modules": [{"id": "02", "modes": []}]})");
    REQUIRE(loadRoutineDefinition(dir / "nomodes.json").error().code == ErrorCode::FileCorrupt); // 04 left 2026-12-05

    // the views index modules by place, so a file lists every module in routine order (rudiment.md section 9-1)
    writeText(dir / "partial.json", R"({"schema_version": 1, "modules": [{"id": "01", "modes": [{"id": "x"}]}]})");
    REQUIRE(loadRoutineDefinition(dir / "partial.json").error().code == ErrorCode::FileCorrupt);
    writeText(dir / "order.json", R"({"schema_version": 1, "modules": [{"id": "02", "modes": [{"id": "x"}]},
                                                                      {"id": "01", "modes": [{"id": "x"}]}]})");
    REQUIRE(loadRoutineDefinition(dir / "order.json").error().code == ErrorCode::FileCorrupt);

    writeText(dir / "custom.json", R"({"schema_version": 1,
                                       "modules": [{"id": "01", "modes": [{"id": "x"}]},
                                                   {"id": "02", "modes": [{"id": "x"}]},
                                                   {"id": "03", "modes": [{"id": "x"}]},
                                                   {"id": "05", "modes": [{"id": "x"}]},
                                                   {"id": "06", "modes": [{"id": "x"}]},
                                                   {"id": "07", "modes": [{"id": "x"}]}],
                                       "weekday_plan": {"tue": {"mode": 5, "keys": ["Eb", "Ab"]}}})");
    const auto custom = loadRoutineDefinition(dir / "custom.json");
    REQUIRE(custom.has_value());
    REQUIRE(custom->weekdayPlan[2].mode == 5);
    REQUIRE(custom->weekdayPlan[2].keys == std::array<theory::PitchClass, 2>{3, 8});
    REQUIRE(custom->weekdayPlan[1].mode == 2); // untouched day keeps the built-in plan
}

TEST_CASE("state: save is atomic with a backup and load round-trips every field")
{
    const auto path = tempDir() / "routine-state.json";
    std::filesystem::remove(path);
    std::filesystem::remove(path.string() + ".bak");
    RoutineState state;
    state.moduleId = "03";
    state.modeId = "closed";
    state.options = {{"strings", "234"}, {"cycle", "3-6"}};
    state.modeOptions = {{"closed", state.options}, {"diatonic-loop", {{"upper", "on"}}}};
    state.keys = {0, 5, 10};
    state.currentKey = 5;
    state.tempoBpm = 84.0;
    state.timeSig = model::TimeSignature{3, 4};
    state.guitarSound = "guitar-nylon";
    REQUIRE(saveRoutineState(path, state).has_value());
    REQUIRE_FALSE(std::filesystem::exists(path.string() + ".bak"));
    REQUIRE(saveRoutineState(path, state).has_value());
    REQUIRE(std::filesystem::exists(path.string() + ".bak"));
    REQUIRE_FALSE(std::filesystem::exists(path.string() + ".tmp"));

    const auto loaded = loadRoutineState(path);
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->moduleId == "03");
    REQUIRE(loaded->modeId == "closed");
    REQUIRE(loaded->options == state.options);
    REQUIRE(loaded->modeOptions == state.modeOptions);
    REQUIRE(loaded->keys == state.keys);
    REQUIRE(loaded->currentKey == 5);
    REQUIRE(loaded->tempoBpm == 84.0);
    REQUIRE(loaded->timeSig == model::TimeSignature{3, 4});
    REQUIRE(loaded->guitarSound == "guitar-nylon");
    REQUIRE(loaded->metronomeSound == "click");

    writeText(path, R"({"schema_version": 1, "tempo_bpm": 500})");
    REQUIRE(loadRoutineState(path).error().code == ErrorCode::FileCorrupt);
}

TEST_CASE("state: the rhythm module's feel is not kept between runs")
{
    // user 2026-12-16: back to "as marked" every time the program starts
    const auto path = tempDir() / "routine-state-feel.json";
    std::filesystem::remove(path);
    RoutineState state;
    state.moduleId = "07";
    state.modeId = "scale";
    state.keys = {0};
    state.options = {{"feel", "swing"}};
    state.modeOptions = {{"scale", state.options}, {"closed", {{"strings", "234"}, {"feel", "swing"}}}};
    REQUIRE(saveRoutineState(path, state).has_value());
    const auto loaded = loadRoutineState(path);
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->options.empty());
    REQUIRE(loaded->modeOptions.at("scale").empty());
    REQUIRE(loaded->modeOptions.at("closed") == std::map<std::string, std::string>{{"strings", "234"}});
    // a file written before the rule still holds one: it is not read back either
    std::stringstream text;
    text << std::ifstream(path).rdbuf();
    nlohmann::json document = nlohmann::json::parse(text.str());
    REQUIRE_FALSE(document["options"].contains("feel"));
    document["options"]["feel"] = "swing";
    document["mode_options"]["scale"]["feel"] = "swing";
    writeText(path, document.dump());
    const auto old = loadRoutineState(path);
    REQUIRE(old.has_value());
    REQUIRE_FALSE(old->options.contains("feel"));
    REQUIRE_FALSE(old->modeOptions.at("scale").contains("feel"));
}
