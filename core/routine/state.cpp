// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/routine/state.h"

#include "core/io/jsonfile.h"
#include "core/theory/constants.h"

#include <nlohmann/json.hpp>

#include <map>
#include <string>
#include <string_view>

namespace cc::routine
{

namespace
{

using nlohmann::json;

Result<std::vector<theory::PitchClass>> parseKeys(const json &node, const std::filesystem::path &path)
{
    std::vector<theory::PitchClass> keys;
    if (!node.is_array()) {
        return fail(ErrorCode::FileCorrupt, path.string(), "keys is not an array");
    }
    for (const auto &k : node) {
        const auto pitch = k.is_string() ? theory::parsePitchClass(k.get<std::string>()) : std::nullopt;
        if (!pitch) {
            return fail(ErrorCode::FileCorrupt, path.string(), "key is not a pitch name");
        }
        keys.push_back(*pitch);
    }
    if (keys.empty()) {
        return fail(ErrorCode::FileCorrupt, path.string(), "keys is empty");
    }
    return keys;
}

Result<model::TimeSignature> parseTimeSig(const json &node, const std::filesystem::path &path)
{
    const int count = node.value("count", 4);
    const int unit = node.value("unit", 4);
    if (count < 1 || count > 32 || (unit != 1 && unit != 2 && unit != 4 && unit != 8 && unit != 16)) {
        return fail(ErrorCode::FileCorrupt, path.string(), "time_signature out of range");
    }
    return model::TimeSignature{count, unit};
}

/// The option that lasts as long as the program runs and is not kept: the rhythm module's feel starts as each
/// pattern is marked every time the program starts (user 2026-12-16). Neither written nor read back; a file
/// from before still holds one.
constexpr std::string_view sessionOnlyOption = "feel";

/// Option name -> value; anything that is not a string is skipped.
std::map<std::string, std::string> parseOptions(const json &options)
{
    std::map<std::string, std::string> parsed;
    for (const auto &[name, value] : options.items()) {
        if (value.is_string() && name != sessionOnlyOption) {
            parsed[name] = value.get<std::string>();
        }
    }
    return parsed;
}

std::map<std::string, std::string> keptOptions(std::map<std::string, std::string> options)
{
    options.erase(std::string(sessionOnlyOption));
    return options;
}

/// The 오늘 조정 fields (2026-12-06): the day, the mode per module, the scale mode per key; all optional.
void parseAdjustment(const json &doc, RoutineState &state)
{
    state.day = doc.value("day", std::string());
    if (const auto lick = doc.find("lick_id"); lick != doc.end() && lick->is_string()) {
        state.lickId = lick->get<std::string>();
    }
    if (const auto rhythm = doc.find("rhythm_id"); rhythm != doc.end() && rhythm->is_string()) {
        state.rhythmId = rhythm->get<std::string>();
    }
    state.moduleModes = parseOptions(doc.value("module_modes", json::object()));
    for (const auto &[keyName, modeValue] : doc.value("scale_mode_by_key", json::object()).items()) {
        const auto pitch = theory::parsePitchClass(keyName);
        if (pitch && modeValue.is_string()) {
            state.scaleModeByKey[*pitch] = modeValue.get<std::string>();
        }
    }
}

} // namespace

Result<RoutineState> loadRoutineState(const std::filesystem::path &path)
{
    auto document = io::readJsonFile(path);
    if (!document) {
        return std::unexpected(document.error());
    }
    const auto version = io::schemaVersionOf(*document, routineStateSchemaVersion, path);
    if (!version) {
        return std::unexpected(version.error());
    }
    RoutineState state;
    const json &doc = *document;
    state.schemaVersion = *version;
    state.moduleId = doc.value("module", state.moduleId);
    state.modeId = doc.value("mode", state.modeId);
    state.options = parseOptions(doc.value("options", json::object()));
    for (const auto &[modeId, options] : doc.value("mode_options", json::object()).items()) {
        state.modeOptions[modeId] = parseOptions(options);
    }
    auto keys = parseKeys(doc.value("keys", json::array({"C"})), path);
    if (!keys) {
        return std::unexpected(keys.error());
    }
    state.keys = std::move(*keys);
    const auto current = theory::parsePitchClass(doc.value("current_key", "C"));
    state.currentKey = current.value_or(state.keys.front());
    parseAdjustment(doc, state);
    state.tempoBpm = doc.value("tempo_bpm", state.tempoBpm);
    if (state.tempoBpm < theory::tempoMinBpm || state.tempoBpm > theory::tempoMaxBpm) {
        return fail(ErrorCode::FileCorrupt, path.string(), "tempo_bpm out of 40..220");
    }
    auto timeSig = parseTimeSig(doc.value("time_signature", json::object()), path);
    if (!timeSig) {
        return std::unexpected(timeSig.error());
    }
    state.timeSig = *timeSig;
    const json sounds = doc.value("sounds", json::object());
    state.metronomeSound = sounds.value("metronome", state.metronomeSound);
    state.guitarSound = sounds.value("guitar", state.guitarSound);
    state.pianoSound = sounds.value("piano", state.pianoSound);
    return state;
}

Result<void> saveRoutineState(const std::filesystem::path &path, const RoutineState &state)
{
    json keys = json::array();
    for (const theory::PitchClass key : state.keys) {
        keys.push_back(std::string(theory::flatName(key)));
    }
    json scaleModes = json::object();
    for (const auto &[key, mode] : state.scaleModeByKey) {
        scaleModes[std::string(theory::flatName(key))] = mode;
    }
    std::map<std::string, std::map<std::string, std::string>> modeOptions;
    for (const auto &[modeId, options] : state.modeOptions) {
        modeOptions[modeId] = keptOptions(options);
    }
    const json document{
        {"schema_version", routineStateSchemaVersion},
        {"module", state.moduleId},
        {"mode", state.modeId},
        {"options", keptOptions(state.options)},
        {"mode_options", modeOptions},
        {"keys", keys},
        {"current_key", std::string(theory::flatName(state.currentKey))},
        {"day", state.day},
        {"module_modes", state.moduleModes},
        {"scale_mode_by_key", scaleModes},
        {"lick_id", state.lickId},
        {"rhythm_id", state.rhythmId},
        {"tempo_bpm", state.tempoBpm},
        {"time_signature", {{"count", state.timeSig.count}, {"unit", state.timeSig.unit}}},
        {"sounds", {{"metronome", state.metronomeSound}, {"guitar", state.guitarSound}, {"piano", state.pianoSound}}},
    };
    return io::writeJsonFileAtomic(path, document);
}

} // namespace cc::routine
