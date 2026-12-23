#pragma once

#include "shared/compat.hpp"
#include "rawaccel.hpp"
#include "DeviceResolver.hpp"
#include "VirtualMouse.hpp"

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <thread>
#include <sys/eventfd.h>

struct libevdev;

namespace rawaccel_linux {

struct MotionEvent {
    int in_x, in_y;    // counts reported by the mouse
    int out_x, out_y;  // counts sent on after acceleration
    double time_ms;
    double dpi_factor; // scales input counts to the normalized DPI
    bool normalized;   // whether a DPI is set for the mouse
};

// Called for each motion report from a mouse that uses the first profile (for the charts).
using EventCallback = std::function<void(const MotionEvent&)>;

class MouseDevice {
public:
    explicit MouseDevice(const std::string& path,
                         VirtualMouse& virtual_mouse,
                         EventCallback event_cb = nullptr);
    ~MouseDevice();

    MouseDevice(const MouseDevice&) = delete;
    MouseDevice& operator=(const MouseDevice&) = delete;

    bool is_mouse() const { return is_mouse_; }
    const std::string& path() const { return path_; }
    std::string device_name() const;
    unsigned vendor_id() const;
    unsigned product_id() const;

    // `report_motion` controls whether movement is passed to the event callback.
    void update_settings(const rawaccel::modifier_settings& settings,
                         const rawaccel::device_config& config,
                         bool report_motion);

    void stop();

private:
    std::string path_;
    int fd_ = -1;
    struct libevdev* dev_ = nullptr;
    bool is_mouse_ = false;

    VirtualMouse& virtual_mouse_;
    EventCallback event_cb_;

    mutable std::shared_mutex settings_mutex_;
    rawaccel::modifier_settings settings_;
    InputParams input_;
    bool normalized_ = false;
    bool report_motion_ = false;
    rawaccel::modifier modifier_;
    rawaccel::speed_processor speed_proc_;

    // Fractional carry-over (sub-count accumulator)
    double frac_x_ = 0.0;
    double frac_y_ = 0.0;

    std::thread thread_;
    std::atomic<bool> running_{false};
    int wakeup_fd_ = -1;

    void run_loop();
    void process_event(int raw_x, int raw_y, double delta_ms);
    void reinit_modifier();
};

} // namespace rawaccel_linux
