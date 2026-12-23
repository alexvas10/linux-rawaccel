#pragma once

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

// Reading and editing the device parts of a settings document.
// Equivalent to the device handling in C# SettingsManager.
namespace DeviceEntries {

struct Device {
    std::string name;
    std::string id;
};

struct Config {
    bool disable      = false;
    int  dpi          = 0;
    int  polling_rate = 0;
};

// A connected mouse and how the settings treat it.
struct Item {
    Device device;
    bool   override_default = false; // whether it has its own entry
    Config config;                   // its own, or the default when not overridden
};

// Parses the daemon's device list, merging devices that share an id.
std::vector<Device> parseList(const nlohmann::json& list);

Config defaultConfig(const nlohmann::json& settings);

std::vector<Item> makeItems(const nlohmann::json& settings, const std::vector<Device>& devices);

// Returns `settings` with the default "disable" flag and the entries for `items` updated.
// Entries for devices that aren't in `items`, and options not shown in the GUI, are kept.
nlohmann::json submit(nlohmann::json settings, bool disable_by_default,
                      const std::vector<Item>& items);

} // namespace DeviceEntries
