// Checks that settings behave the way the Windows driver treats them.
#include "DeviceResolver.hpp"
#include "SettingsLoader.hpp"

#include <clocale>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace rawaccel_linux;
using nlohmann::json;

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

static std::string rejection(const json& j) {
    try { settings_from_json(j.dump()); } catch (const std::exception& e) { return e.what(); }
    return {};
}

static std::string profile_for(const LoadedSettings& s, const char* name, unsigned vid, unsigned pid) {
    return wchar_to_utf8(resolve_device(s, name, vid, pid).modifier->prof.name);
}

static const char* DPI_KEY  = "DPI (normalizes input speed unit: counts/ms -> in/s)";
static const char* RATE_KEY = "Polling rate Hz (keep at 0 for automatic adjustment)";
static const char* LOCK_KEY = "Use constant time interval based on polling rate";
static const char* ACCEL_X  = "Whole or horizontal accel parameters";

static json two_profiles() {
    return {
        {"version", "1.7.1"},
        {"defaultDeviceConfig", {{"disable", false}, {DPI_KEY, 0}, {RATE_KEY, 0}}},
        {"profiles", {
            {{"name", "default"}, {"Output DPI", 800.0}},
            {{"name", "précis"}, {"Output DPI", 400.0},
             {ACCEL_X, {{"mode", "lut"}, {"Gain / Velocity", true}, {"data", {1, 1, 10, 20}}}}},
        }},
        {"devices", {
            {{"name", "HID-compliant mouse"}, {"profile", "précis"},
             {"id", "HID\\VID_046D&PID_C08B&MI_00"},
             {"config", {{"disable", false}, {DPI_KEY, 1600}, {RATE_KEY, 1000}, {LOCK_KEY, true}}}},
            {{"name", "Named Mouse"}, {"profile", "missing"}, {"id", nullptr},
             {"config", {{"disable", true}, {DPI_KEY, 0}, {RATE_KEY, 0}}}},
        }},
    };
}

static void test_input_params() {
    rawaccel::device_config cfg;
    CHECK(near(make_input_params(cfg).dpi_factor, 1.0));
    cfg.dpi = 1600;
    CHECK(near(make_input_params(cfg).dpi_factor, 0.625));
    cfg.dpi = 500;
    CHECK(near(make_input_params(cfg).dpi_factor, 2.0));

    // No rate: measured time, clamped to the default limits
    auto p = make_input_params(cfg);
    CHECK(near(p.report_time(4.0), 4.0));
    CHECK(near(p.report_time(0.0), rawaccel::DEFAULT_TIME_MIN));
    CHECK(near(p.report_time(-5.0), rawaccel::DEFAULT_TIME_MIN));
    CHECK(near(p.report_time(HUGE_VAL), rawaccel::DEFAULT_TIME_MAX));

    // Rate alone only raises the minimum
    cfg.polling_rate = 500;
    p = make_input_params(cfg);
    CHECK(near(p.report_time(0.5), 2.0));
    CHECK(near(p.report_time(8.0), 8.0));

    // Rate + constant interval ignores the measured time
    cfg.poll_time_lock = true;
    p = make_input_params(cfg);
    CHECK(near(p.report_time(0.5), 2.0));
    CHECK(near(p.report_time(8.0), 2.0));

    // Constant interval without a rate has no effect
    cfg.polling_rate = 0;
    CHECK(near(make_input_params(cfg).report_time(8.0), 8.0));
}

// The same hand movement must produce the same cursor travel at any normalized DPI
static void test_dpi_normalization() {
    rawaccel::modifier_settings ms{};
    ms.prof.accel_x.mode = rawaccel::accel_mode::classic;
    rawaccel::init_data(ms);
    rawaccel::modifier mod(ms);

    auto travel = [&](int dpi, double counts) {
        rawaccel::device_config cfg;
        cfg.dpi = dpi;
        rawaccel::speed_processor sp;
        sp.init(ms.prof.speed_processor_args);
        vec2d v{counts, 0};
        mod.modify(v, sp, ms, make_input_params(cfg).dpi_factor, 1.0);
        return v.x;
    };
    CHECK(near(travel(1000, 10), travel(1600, 16)));
    CHECK(near(travel(1000, 10), travel(500, 5)));
    CHECK(travel(1000, 10) > 10);
}

static void test_vid_pid() {
    auto is = [](const char* id, unsigned vid, unsigned pid) {
        auto r = parse_vid_pid(id);
        return r && r->first == vid && r->second == pid;
    };
    CHECK(is("HID\\VID_046D&PID_C08B&MI_00", 0x046D, 0xC08B));
    CHECK(is("hid\\vid_046d&pid_c08b", 0x046D, 0xC08B));
    CHECK(is("HID\\{00001124-0000-1000-8000-00805F9B34FB}_VID&0002046D_PID&B013", 0x046D, 0xB013));
    CHECK(!parse_vid_pid(""));
    CHECK(!parse_vid_pid("HID\\VID_046D"));
    CHECK(!parse_vid_pid("ACPI\\PNP0F13"));
    CHECK(!parse_vid_pid("VID_&PID_"));
}

static void test_device_resolution() {
    auto s = settings_from_json(two_profiles().dump());
    CHECK(s.profiles.size() == 2);
    CHECK(s.devices.size() == 2);

    // Windows name differs from the Linux one, so this has to match by id
    CHECK(profile_for(s, "Logitech G502", 0x046D, 0xC08B) == "précis");
    CHECK(resolve_device(s, "Logitech G502", 0x046D, 0xC08B).config.dpi == 1600);

    // By name; its profile does not exist, so the first one applies
    CHECK(profile_for(s, "Named Mouse", 1, 2) == "default");
    CHECK(resolve_device(s, "Named Mouse", 1, 2).config.disable);

    CHECK(profile_for(s, "Other", 1, 2) == "default");
    CHECK(!resolve_device(s, "Other", 1, 2).config.disable);
}

static void test_round_trip() {
    auto first = json::parse(settings_to_json(settings_from_json(two_profiles().dump())));
    CHECK(first["profiles"].size() == 2);
    CHECK(first["profiles"][1]["name"] == "précis");
    CHECK(near(first["profiles"][1]["Output DPI"].get<double>(), 400.0));
    CHECK(first["profiles"][1][ACCEL_X]["data"].size() == 4);
    CHECK(first["devices"][0]["config"][DPI_KEY] == 1600);
    CHECK(first == json::parse(settings_to_json(settings_from_json(first.dump()))));
}

static void test_validation() {
    CHECK(rejection(two_profiles()).empty());

    auto j = two_profiles();
    j["profiles"][1][ACCEL_X]["data"] = json::array();
    CHECK(rejection(j).find("précis") != std::string::npos);

    j = two_profiles();
    j["profiles"][0]["Output DPI"] = 0.0;
    CHECK(!rejection(j).empty());

    j = two_profiles();
    j["defaultDeviceConfig"][DPI_KEY] = -1;
    CHECK(!rejection(j).empty());

    j = two_profiles();
    j["devices"][0]["config"]["minimumTime"] = 0.0;
    CHECK(!rejection(j).empty());

    CHECK(!rejection("not an object").empty());

    // The built-in defaults have to pass
    CHECK(rejection(json::object()).empty());
    CHECK(rejection(json::parse(settings_to_json(LoadedSettings{}))).empty());
}

int main() {
    if (!std::setlocale(LC_CTYPE, "C.UTF-8")) std::setlocale(LC_CTYPE, "");

    test_input_params();
    test_dpi_normalization();
    test_vid_pid();
    test_device_resolution();
    test_round_trip();
    test_validation();

    if (failures == 0) printf("all tests passed\n");
    return failures != 0;
}
