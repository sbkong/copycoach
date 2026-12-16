// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/routine/definition.h"

#include "core/io/jsonfile.h"
#include "core/theory/pitch.h"
#include "core/theory/scaleform.h"

#include <nlohmann/json.hpp>

#include <string_view>

namespace cc::routine
{

namespace
{

using nlohmann::json;

constexpr std::array<std::string_view, 7> weekdayKeys{"sun", "mon", "tue", "wed", "thu", "fri", "sat"};

std::unexpected<Error> corrupt(const std::filesystem::path &path, std::string detail)
{
    return fail(ErrorCode::FileCorrupt, path.string(), std::move(detail));
}

Result<std::vector<std::string>>
parseOptionValues(const json &values, const std::string &where, const std::filesystem::path &path)
{
    if (!values.is_array() || values.empty()) {
        return corrupt(path, where + " is not a non-empty array");
    }
    std::vector<std::string> out;
    out.reserve(values.size());
    for (const auto &v : values) {
        if (!v.is_string()) {
            return corrupt(path, where + " has a non-string value");
        }
        out.push_back(v.get<std::string>());
    }
    return out;
}

Result<ModeDefinition> parseMode(const json &node, const std::filesystem::path &path)
{
    if (!node.is_object() || !node.value("id", json()).is_string()) {
        return corrupt(path, "mode without string id");
    }
    ModeDefinition mode{node["id"], node.value("name", ""), {}};
    for (const auto &[name, values] : node.value("options", json::object()).items()) {
        auto parsed = parseOptionValues(values, "option " + name + " of mode " + mode.id, path);
        if (!parsed) {
            return std::unexpected(parsed.error());
        }
        mode.options[name] = std::move(*parsed);
    }
    return mode;
}

Result<ModuleDefinition> parseModule(const json &node, const std::filesystem::path &path)
{
    const std::string id = node.value("id", "");
    if (moduleIndexOf(id) < 0) {
        return corrupt(path, "unknown module id \"" + id + "\"");
    }
    ModuleDefinition module{id, node.value("name", ""), node.value("default_minutes", 10), {}};
    if (module.defaultMinutes <= 0) {
        return corrupt(path, "module " + id + " default_minutes must be positive");
    }
    for (const auto &modeNode : node.value("modes", json::array())) {
        auto mode = parseMode(modeNode, path);
        if (!mode) {
            return std::unexpected(mode.error());
        }
        module.modes.push_back(std::move(*mode));
    }
    if (module.modes.empty()) {
        return corrupt(path, "module " + id + " has no modes"); // 04 라인 left the app 2026-12-05 (TODO.md)
    }
    return module;
}

Result<theory::WeekdayPlan> parseWeekday(const json &node, theory::Weekday day, const std::filesystem::path &path)
{
    theory::WeekdayPlan plan = theory::defaultWeekdayPlan(day);
    if (!node.is_object()) {
        return corrupt(path, "weekday_plan entry is not an object");
    }
    const int mode = node.value("mode", plan.mode);
    if (mode < 1 || mode > theory::modeCount) {
        return corrupt(path, "weekday mode out of 1..7");
    }
    plan.mode = mode;
    const json keys = node.value("keys", json("auto"));
    if (keys.is_string() && keys.get<std::string>() == "auto") {
        return plan;
    }
    if (!keys.is_array() || keys.size() != 2) {
        return corrupt(path, "weekday keys must be \"auto\" or two pitch names");
    }
    for (std::size_t i = 0; i < 2; ++i) {
        const auto pitch = keys[i].is_string() ? theory::parsePitchClass(keys[i].get<std::string>()) : std::nullopt;
        if (!pitch) {
            return corrupt(path, "weekday key is not a pitch name");
        }
        plan.keys[i] = pitch.value_or(0);
    }
    plan.review = false;
    return plan;
}

} // namespace

Result<RoutineDefinition> loadRoutineDefinition(const std::filesystem::path &path)
{
    auto document = io::readJsonFile(path);
    if (!document) {
        return std::unexpected(document.error());
    }
    const auto version = io::schemaVersionOf(*document, routineSchemaVersion, path);
    if (!version) {
        return std::unexpected(version.error());
    }
    RoutineDefinition definition;
    definition.schemaVersion = *version;
    const json modules = document->value("modules", json());
    if (!modules.is_array() || modules.empty()) {
        return corrupt(path, "modules missing");
    }
    for (const auto &node : modules) {
        auto module = parseModule(node, path);
        if (!module) {
            return std::unexpected(module.error());
        }
        // the views index modules by place (timer segment, settings row): the file must list all of them in order
        if (moduleIndexOf(module->id) != static_cast<int>(definition.modules.size())) {
            return corrupt(path, "module \"" + module->id + "\" is out of order");
        }
        definition.modules.push_back(std::move(*module));
    }
    if (definition.modules.size() != moduleIds.size()) {
        return corrupt(path, "modules incomplete");
    }
    const json plan = document->value("weekday_plan", json::object());
    for (std::size_t day = 0; day < weekdayKeys.size(); ++day) {
        const auto weekday = static_cast<theory::Weekday>(day);
        auto parsed = parseWeekday(plan.value(std::string(weekdayKeys[day]), json::object()), weekday, path);
        if (!parsed) {
            return std::unexpected(parsed.error());
        }
        definition.weekdayPlan[day] = *parsed;
    }
    return definition;
}

namespace
{

/// 05: alternate picking across strings (user 2026-12-10; docs/features/rudiment.md sections 4 and 15). Three shapes:
/// two strings (neighbours or one string skipped, a note count each, three ways), a three-string roll, a pedal.
ModuleDefinition rudimentModule()
{
    const std::vector<std::string> pairs{"54", "65", "43", "32", "21", "64", "53", "42", "31"};
    const std::vector<std::string> strokes{"down", "up"};
    return ModuleDefinition{
        "05",
        "루디먼트",
        5,
        {ModeDefinition{"two-string",
                        "두 줄",
                        {{"pair", pairs},
                         {"notes", {"1", "2", "3", "4"}},
                         {"notes_high", {"same", "1", "2", "3", "4"}},
                         {"way", {"up", "down", "both"}},
                         {"start", strokes}}},
         ModeDefinition{"multi-string",
                        "여러 줄",
                        {{"span", {"64", "53", "42", "31", "63", "52", "41", "62", "51", "61"}},
                         {"per", {"1", "2", "3", "4"}},
                         {"skip", {"off", "on"}},
                         {"way", {"up", "down", "both"}},
                         {"start", strokes}}},
         ModeDefinition{"three-string",
                        "세 줄 롤",
                        {{"set", {"234", "123", "345", "456"}}, {"roll", {"forward", "backward"}}, {"start", strokes}}},
         ModeDefinition{"pedal-tone",
                        "페달",
                        {{"pair", pairs}, {"hold", {"low", "high"}}, {"moves", {"2", "3", "4"}}, {"start", strokes}}}}};
}

/// 06: the user's registered licks (user 2026-12-11; docs/features/lick.md). One mode, no options: which lick is
/// played is not a value list, it is whatever the lick folder holds.
ModuleDefinition lickModule()
{
    return ModuleDefinition{"06", "릭", 10, {ModeDefinition{"lick", "릭", {}}}};
}

/// 07: rhythm patterns the user registered, played on one note, a scale or a chord (user 2026-12-15;
/// docs/features/rhythm.md). The modes are how the notes are chosen; which pattern is played is whatever the
/// rhythm folder holds, like a lick.
ModuleDefinition rhythmModule()
{
    const std::map<std::string, std::vector<std::string>> options{{"feel", {"written", "straight", "swing"}}};
    return ModuleDefinition{"07",
                            "리듬",
                            10,
                            {ModeDefinition{"one-note", "한 음", options},
                             ModeDefinition{"scale", "스케일", options},
                             ModeDefinition{"chord-tone", "코드톤", options}}};
}

/// Module 01: three fingering patterns over the same options (user 2026-12-07; routine-spec.md section 3.1).
ModuleDefinition scaleModule()
{
    const std::map<std::string, std::vector<std::string>> options{{"root_on", {"5A", "6E"}},
                                                                  {"mode", {"1", "2", "3", "4", "5", "6", "7"}}};
    return ModuleDefinition{"01",
                            "스케일",
                            10,
                            {ModeDefinition{"diagonal", "대각선", options},
                             ModeDefinition{"vertical", "수직", options},
                             ModeDefinition{"horizontal", "수평", options}}};
}

} // namespace

RoutineDefinition builtInRoutineDefinition()
{
    RoutineDefinition definition;
    definition.modules = {
        scaleModule(),
        ModuleDefinition{
            "02",
            "쉘 + 드롭 2",
            10,
            {ModeDefinition{"diatonic-loop",
                            "다이어토닉 루프",
                            {{"order", {"circle5", "scale"}}, {"upper", {"off", "on"}}}},
             ModeDefinition{"secondary-dominant", "세컨더리 도미넌트", {{"upper", {"off", "diatonic", "chromatic"}}}}}},
        ModuleDefinition{"03",
                         "트라이어드",
                         10,
                         {ModeDefinition{"closed",
                                         "클로즈드",
                                         {{"strings", {"123", "234", "345", "456"}},
                                          {"inversion", {"auto", "root", "1st", "2nd"}},
                                          {"cycle", {"2-7", "3-6", "4-5"}},
                                          {"direction", {"up", "down"}}}},
                          ModeDefinition{"open", "오픈", {{"cycle", {"2-7", "3-6"}}, {"direction", {"up", "down"}}}}}},
        rudimentModule(),
        lickModule(),
        rhythmModule(),
    }; // 04 라인 (Wes lines) left the app 2026-12-05: user, until the fingerings are confirmed (TODO.md)
    for (std::size_t day = 0; day < definition.weekdayPlan.size(); ++day) {
        definition.weekdayPlan[day] = theory::defaultWeekdayPlan(static_cast<theory::Weekday>(day));
    }
    return definition;
}

} // namespace cc::routine
