#include "DeviceEntries.hpp"

#include "SettingsManager.hpp"
#include "daemon/DeviceResolver.hpp"

#include <algorithm>

using nlohmann::json;

namespace DeviceEntries {

static const char* DPI_KEY  = "DPI (normalizes input speed unit: counts/ms -> in/s)";
static const char* RATE_KEY = "Polling rate Hz (keep at 0 for automatic adjustment)";

static std::string stringAt(const json& j, const char* key) {
    auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

static Config readConfig(const json& j) {
    Config c;
    if (!j.is_object()) return c;
    c.disable      = j.value("disable", false);
    c.dpi          = j.value("dpi", j.value(DPI_KEY, 0));
    c.polling_rate = j.value("pollingRate", j.value(RATE_KEY, 0));
    return c;
}

static void writeConfig(json& j, const Config& c) {
    if (!j.is_object()) j = json::object();
    // The short names take priority when loading, so they can't stay behind
    j.erase("dpi");
    j.erase("pollingRate");
    j["disable"] = c.disable;
    j[DPI_KEY]   = c.dpi;
    j[RATE_KEY]  = c.polling_rate;
}

static bool appliesTo(const json& entry, const Device& device) {
    if (!entry.is_object()) return false;
    const auto ids = rawaccel_linux::parse_vid_pid(device.id);
    if (!ids) return false;
    return rawaccel_linux::entry_matches(stringAt(entry, "id"), stringAt(entry, "name"),
                                         device.name, ids->first, ids->second);
}

std::vector<Device> parseList(const json& list) {
    std::vector<Device> devices;
    if (!list.is_array()) return devices;
    for (const auto& j : list) {
        Device d{stringAt(j, "name"), stringAt(j, "id")};
        const bool seen = std::any_of(devices.begin(), devices.end(),
                                      [&](const Device& other) { return other.id == d.id; });
        if (!seen) devices.push_back(d);
    }
    std::sort(devices.begin(), devices.end(),
              [](const Device& a, const Device& b) { return a.name < b.name; });
    return devices;
}

Config defaultConfig(const json& settings) {
    const json& cfg = SettingsManager::configNode(settings);
    auto it = cfg.find("defaultDeviceConfig");
    return it != cfg.end() ? readConfig(*it) : Config{};
}

std::vector<Item> makeItems(const json& settings, const std::vector<Device>& devices) {
    const json& cfg = SettingsManager::configNode(settings);
    const json entries = cfg.value("devices", json::array());

    std::vector<Item> items;
    for (const auto& device : devices) {
        Item item{device, false, defaultConfig(settings)};
        for (const auto& entry : entries) {
            if (!appliesTo(entry, device)) continue;
            item.override_default = true;
            item.config = readConfig(entry.value("config", json::object()));
            break;
        }
        items.push_back(item);
    }
    return items;
}

json submit(json settings, bool disable_by_default, const std::vector<Item>& items) {
    json& cfg = SettingsManager::configNode(settings);

    Config defaults = defaultConfig(settings);
    defaults.disable = disable_by_default;
    writeConfig(cfg["defaultDeviceConfig"], defaults);

    json& entries = cfg["devices"];
    if (!entries.is_array()) entries = json::array();

    for (const auto& item : items) {
        auto applies = [&](const json& entry) { return appliesTo(entry, item.device); };

        if (!item.override_default) {
            // Every match has to go, or the next one would take effect instead
            entries.erase(std::remove_if(entries.begin(), entries.end(), applies), entries.end());
            continue;
        }

        auto it = std::find_if(entries.begin(), entries.end(), applies);
        if (it != entries.end()) {
            writeConfig((*it)["config"], item.config);
            continue;
        }

        std::string profile;
        const json profiles = cfg.value("profiles", json::array());
        if (!profiles.empty()) profile = stringAt(profiles[0], "name");

        json entry = {{"name", item.device.name}, {"profile", profile}, {"id", item.device.id},
                      {"config", cfg["defaultDeviceConfig"]}};
        writeConfig(entry["config"], item.config);
        entries.push_back(entry);
    }
    return settings;
}

} // namespace DeviceEntries
