#pragma once

#include "shared/compat.hpp"
#include "rawaccel.hpp"

#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace rawaccel_linux {

struct LoadedSettings {
    // Never empty. The first profile applies to any device without its own.
    std::vector<rawaccel::modifier_settings> profiles = std::vector<rawaccel::modifier_settings>(1);
    rawaccel::device_config default_device_cfg;
    std::vector<rawaccel::device_settings> devices;
    std::string version;
};

// Load settings from a JSON string (Windows-compatible format).
// Throws std::exception if the JSON is malformed or any setting is invalid.
LoadedSettings settings_from_json(const std::string& json_str);

std::string wchar_to_utf8(const wchar_t* ws);

// Serialize settings back to Windows-compatible JSON string.
std::string settings_to_json(const LoadedSettings& s);

// Load from file path; returns default settings if file doesn't exist.
LoadedSettings load_settings_file(const std::string& path);

// Save to file path; creates directory if needed.
void save_settings_file(const std::string& path, const LoadedSettings& s);

} // namespace rawaccel_linux
