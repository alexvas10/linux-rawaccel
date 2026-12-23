#pragma once

#include "SettingsLoader.hpp"

#include <optional>
#include <string>
#include <utility>

namespace rawaccel_linux {

// Per-device input handling derived from a device_config.
// Mirrors DeviceSetup() in driver/driver.cpp.
struct InputParams {
    bool   enabled        = true;
    double dpi_factor     = 1.0;
    bool   fixed_interval = false;
    rawaccel::time_clamp clamp;

    // Time (ms) to attribute to a report, given the measured time since the last one.
    double report_time(double measured_ms) const {
        if (fixed_interval) return clamp.min;
        return rawaccel::clampsd(measured_ms, clamp.min, clamp.max);
    }
};

InputParams make_input_params(const rawaccel::device_config& cfg);

// Extracts vendor/product from a Windows hardware id, e.g.
// "HID\VID_046D&PID_C08B&MI_00" (USB) or "..._VID&0002046D_PID&B013" (Bluetooth).
std::optional<std::pair<unsigned, unsigned>> parse_vid_pid(const std::string& id);

// The id a "devices" entry uses for this mouse, e.g. "HID\VID_046D&PID_C08B".
std::string make_device_id(unsigned vendor, unsigned product);

// Whether a "devices" entry applies to this mouse: by vendor/product id, or by exact name.
bool entry_matches(const std::string& entry_id, const std::string& entry_name,
                   const std::string& name, unsigned vendor, unsigned product);

struct ResolvedDevice {
    const rawaccel::modifier_settings* modifier; // points into the LoadedSettings
    rawaccel::device_config config;
};

// Picks the profile and config for a mouse: the first "devices" entry matching by
// vendor/product id or by name wins, otherwise the first profile and default config.
// `s.profiles` must not be empty.
ResolvedDevice resolve_device(const LoadedSettings& s, const std::string& name,
                              unsigned vendor, unsigned product);

} // namespace rawaccel_linux
