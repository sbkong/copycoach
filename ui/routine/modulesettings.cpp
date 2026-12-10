// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/modulesettings.h"

#include "core/routine/definition.h"
#include "generated/settingkeys.h"
#include "ui/shell/settings.h"

#include <string>

namespace cc::ui
{

namespace
{

using nlohmann::json;

std::string idOf(int module)
{
    return std::string(routine::moduleIds.at(static_cast<std::size_t>(module)));
}

/// The module's entry in a stored value: by id in the object, by place in an old array, null when it has none.
json storedEntry(const json &stored, int module)
{
    const auto place = static_cast<std::size_t>(module);
    if (stored.is_object()) {
        return stored.value(idOf(module), json());
    }
    return stored.is_array() && place < stored.size() ? stored[place] : json();
}

} // namespace

int moduleMinutes(const Settings &settings, int module)
{
    const setting::Key key = setting::Key::PracticeTimerMinutes;
    const json stored = storedEntry(settings.value(key), module);
    return stored.is_number_integer() ? stored.get<int>() : Settings::defaultValue(key).at(idOf(module)).get<int>();
}

bool moduleEnabled(const Settings &settings, int module)
{
    const setting::Key key = setting::Key::PracticeModuleEnabled;
    const json stored = storedEntry(settings.value(key), module);
    return stored.is_boolean() ? stored.get<bool>() : Settings::defaultValue(key).at(idOf(module)).get<bool>();
}

void setModuleMinutes(Settings &settings, int module, int minutes)
{
    json all = json::object(); // every module, so an old array becomes the id-keyed object in one write
    for (int each = 0; each < routine::moduleCount; ++each) {
        all[idOf(each)] = each == module ? minutes : moduleMinutes(settings, each);
    }
    settings.setValue(setting::Key::PracticeTimerMinutes, all);
}

void setModuleEnabled(Settings &settings, int module, bool enabled)
{
    json all = json::object();
    for (int each = 0; each < routine::moduleCount; ++each) {
        all[idOf(each)] = each == module ? enabled : moduleEnabled(settings, each);
    }
    settings.setValue(setting::Key::PracticeModuleEnabled, all);
}

} // namespace cc::ui
