#pragma once

#include "shared/compat.hpp"
#include "rawaccel.hpp"
#include <nlohmann/json.hpp>
#include <string>

// Serializes/deserializes GUI-side settings (Windows-compatible JSON).
// Separate from the daemon's SettingsLoader (avoids linking daemon into GUI).
namespace SettingsManager {

static constexpr const char* SYSTEM_SETTINGS = "/etc/rawaccel/settings.json";

// Returns the user cache path (~/.config/rawaccel/settings.json)
std::string userCachePath();

// The part of a settings document that holds the profiles and devices: the
// document itself, or its "Driver settings" object in files from old versions.
nlohmann::json& configNode(nlohmann::json& root);
const nlohmann::json& configNode(const nlohmann::json& root);

// Convert C++ profile → Windows-compatible JSON object.
// If `base` is the previously loaded settings document, fields without GUI
// controls (profile name, smoothing halflives, L/R and U/D DPI ratios,
// device configs, extra profiles) are preserved instead of reset — mirrors
// the Windows grapher's SetHiddenOptions behavior.
nlohmann::json profileToJson(const rawaccel::modifier_settings& settings,
                             const nlohmann::json& base = nlohmann::json());

// Convert Windows-compatible JSON → C++ profile
rawaccel::modifier_settings profileFromJson(const nlohmann::json& j);

// Whether two sets give the same acceleration, ignoring fields their mode doesn't use.
bool equivalent(const rawaccel::accel_args& a, const rawaccel::accel_args& b);

// Load from file; null if it is missing or malformed.
nlohmann::json loadJson(const std::string& path);

// Save to file
void saveJson(const std::string& path, const nlohmann::json& j);

} // namespace SettingsManager
