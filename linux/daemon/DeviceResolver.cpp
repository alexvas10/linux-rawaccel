#include "DeviceResolver.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cwchar>

namespace rawaccel_linux {

InputParams make_input_params(const rawaccel::device_config& cfg) {
    InputParams p;
    p.enabled    = !cfg.disable;
    p.dpi_factor = cfg.dpi > 0 ? rawaccel::NORMALIZED_DPI / cfg.dpi : 1.0;
    p.clamp      = cfg.clamp;

    if (cfg.polling_rate > 0) {
        const double interval = 1000.0 / cfg.polling_rate;
        p.clamp.min = interval;
        if (cfg.poll_time_lock) {
            p.fixed_interval = true;
            p.clamp.max = interval;
        }
    }
    return p;
}

// Reads the hex number after `tag` ("VID"/"PID") and a '_' or '&' separator.
// Bluetooth ids prefix the vendor with its source, so only the low 16 bits count.
static std::optional<unsigned> hex_after(const std::string& id, const std::string& tag) {
    for (size_t pos = id.find(tag); pos != std::string::npos; pos = id.find(tag, pos + 1)) {
        size_t i = pos + tag.size();
        if (i >= id.size() || (id[i] != '_' && id[i] != '&')) continue;
        ++i;

        size_t digits = 0;
        unsigned value = 0;
        for (; i < id.size() && digits < 8 && std::isxdigit(static_cast<unsigned char>(id[i])); ++i, ++digits)
            value = value * 16 + std::stoul(id.substr(i, 1), nullptr, 16);
        if (digits >= 4) return value & 0xFFFF;
    }
    return std::nullopt;
}

std::optional<std::pair<unsigned, unsigned>> parse_vid_pid(const std::string& id) {
    std::string upper = id;
    std::transform(upper.begin(), upper.end(), upper.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    auto vid = hex_after(upper, "VID");
    auto pid = hex_after(upper, "PID");
    if (!vid || !pid) return std::nullopt;
    return std::make_pair(*vid, *pid);
}

std::string make_device_id(unsigned vendor, unsigned product) {
    char buf[32];
    snprintf(buf, sizeof(buf), "HID\\VID_%04X&PID_%04X", vendor & 0xFFFF, product & 0xFFFF);
    return buf;
}

bool entry_matches(const std::string& entry_id, const std::string& entry_name,
                   const std::string& name, unsigned vendor, unsigned product) {
    auto ids = parse_vid_pid(entry_id);
    if (ids && ids->first == vendor && ids->second == product) return true;
    return !name.empty() && entry_name == name;
}

ResolvedDevice resolve_device(const LoadedSettings& s, const std::string& name,
                              unsigned vendor, unsigned product) {
    ResolvedDevice out{&s.profiles.front(), s.default_device_cfg};

    for (const auto& ds : s.devices) {
        if (!entry_matches(wchar_to_utf8(ds.id), wchar_to_utf8(ds.name), name, vendor, product))
            continue;

        out.config = ds.config;
        // An unknown profile name falls back to the first profile, as on Windows
        for (const auto& ms : s.profiles) {
            if (std::wcscmp(ms.prof.name, ds.profile) == 0) {
                out.modifier = &ms;
                break;
            }
        }
        break;
    }
    return out;
}

} // namespace rawaccel_linux
