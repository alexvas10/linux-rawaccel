#include "MouseDevice.hpp"

#include <climits>
#include <cmath>
#include <cstring>
#include <ctime>
#include <stdexcept>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

#include <libevdev/libevdev.h>
#include <linux/input.h>

namespace rawaccel_linux {

MouseDevice::MouseDevice(const std::string& path,
                         VirtualMouse& virtual_mouse,
                         EventCallback event_cb)
    : path_(path)
    , virtual_mouse_(virtual_mouse)
    , event_cb_(std::move(event_cb))
{
    fd_ = open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (fd_ < 0) return;

    if (libevdev_new_from_fd(fd_, &dev_) < 0) {
        close(fd_);
        fd_ = -1;
        return;
    }

    // Only process relative-input devices that have X and Y axes
    is_mouse_ = libevdev_has_event_type(dev_, EV_REL)
             && libevdev_has_event_code(dev_, EV_REL, REL_X)
             && libevdev_has_event_code(dev_, EV_REL, REL_Y);

    // Exclude our own virtual output device — otherwise we'd grab and read back
    // the events we just emitted, feeding back into itself forever.
    if (is_mouse_
        && libevdev_get_id_vendor(dev_)  == VirtualMouse::VENDOR_ID
        && libevdev_get_id_product(dev_) == VirtualMouse::PRODUCT_ID) {
        is_mouse_ = false;
    }

    if (!is_mouse_) return;

    // Report intervals feed the speed calculation, so they must not follow
    // wall-clock adjustments (NTP, manual changes)
    libevdev_set_clock_id(dev_, CLOCK_MONOTONIC);

    // Grab device exclusively so X11/Wayland see only our virtual output
    if (libevdev_grab(dev_, LIBEVDEV_GRAB) < 0) {
        fprintf(stderr, "rawacceld: WARNING: could not grab %s (%s) — "
                "acceleration will not be applied to this device\n",
                path.c_str(), libevdev_get_name(dev_));
    }

    rawaccel::init_data(settings_);
    modifier_ = rawaccel::modifier(settings_);
    speed_proc_.init(settings_.prof.speed_processor_args);

    wakeup_fd_ = eventfd(0, EFD_CLOEXEC);
    running_ = true;
    thread_ = std::thread(&MouseDevice::run_loop, this);
}

MouseDevice::~MouseDevice() {
    stop();
    if (wakeup_fd_ >= 0) close(wakeup_fd_);
    if (dev_) {
        libevdev_grab(dev_, LIBEVDEV_UNGRAB);
        libevdev_free(dev_);
    }
    if (fd_ >= 0) close(fd_);
}

std::string MouseDevice::device_name() const {
    if (dev_) return libevdev_get_name(dev_);
    return {};
}

unsigned MouseDevice::vendor_id() const {
    return dev_ ? libevdev_get_id_vendor(dev_) : 0;
}

unsigned MouseDevice::product_id() const {
    return dev_ ? libevdev_get_id_product(dev_) : 0;
}

void MouseDevice::update_settings(const rawaccel::modifier_settings& settings,
                                   const rawaccel::device_config& config,
                                   bool report_motion)
{
    std::unique_lock lock(settings_mutex_);
    settings_      = settings;
    input_         = make_input_params(config);
    normalized_    = config.dpi > 0;
    report_motion_ = report_motion;
    reinit_modifier();
}

void MouseDevice::stop() {
    running_ = false;
    if (wakeup_fd_ >= 0) {
        uint64_t val = 1;
        write(wakeup_fd_, &val, sizeof(val));
    }
    if (thread_.joinable()) thread_.join();
}

void MouseDevice::reinit_modifier() {
    rawaccel::init_data(settings_);
    modifier_ = rawaccel::modifier(settings_);
    speed_proc_.init(settings_.prof.speed_processor_args);
    frac_x_ = 0.0;
    frac_y_ = 0.0;
}

void MouseDevice::run_loop() {
    struct input_event ev{};
    int acc_x = 0, acc_y = 0;
    struct timeval last_time{};
    bool has_last = false;
    bool in_sync = false;

    struct pollfd pfds[2]{};
    pfds[0].fd = fd_;
    pfds[0].events = POLLIN;
    pfds[1].fd = wakeup_fd_;
    pfds[1].events = POLLIN;

    while (running_) {
        // Wait for data on the mouse fd or a stop() wakeup.
        // O_NONBLOCK on the fd means libevdev_next_event(NORMAL) returns -EAGAIN
        // when libevdev's internal buffer is exhausted, so we can safely drain
        // all buffered events in the inner loop below without blocking.
        if (!in_sync) {
            if (poll(pfds, 2, -1) <= 0) continue;
            if (pfds[1].revents & POLLIN) break; // stop() was called
            if (!(pfds[0].revents & POLLIN)) continue;
        }

        // Drain all events libevdev has buffered (it reads up to 64 at a time
        // from the kernel, so one poll() wakeup may cover many events).
        while (running_) {
            int flags = in_sync ? LIBEVDEV_READ_FLAG_SYNC : LIBEVDEV_READ_FLAG_NORMAL;
            int rc = libevdev_next_event(dev_, flags, &ev);

            if (rc == LIBEVDEV_READ_STATUS_SYNC) {
                in_sync = true;
                continue;
            }

            if (rc == -EAGAIN) {
                in_sync = false;
                break; // Buffer exhausted — go back to poll()
            }

            if (rc < 0) {
                fprintf(stderr, "rawacceld: device %s disconnected\n", path_.c_str());
                goto done;
            }

            if (ev.type == EV_REL) {
                if (ev.code == REL_X) acc_x += ev.value;
                else if (ev.code == REL_Y) acc_y += ev.value;
                else {
                    // Wheel and other relative axes pass through verbatim
                    virtual_mouse_.emit_event(ev.type, ev.code, ev.value);
                }
            } else if (ev.type == EV_KEY) {
                // All button events pass through verbatim
                virtual_mouse_.emit_event(ev.type, ev.code, ev.value);
            } else if (ev.type == EV_SYN && ev.code == SYN_REPORT) {
                // Time every report, not just motion, as the Windows driver does.
                // Before the first one the mouse was idle, so clamp to the maximum.
                double measured_ms = HUGE_VAL;
                if (has_last) {
                    measured_ms = (ev.time.tv_sec - last_time.tv_sec) * 1000.0
                                + (ev.time.tv_usec - last_time.tv_usec) / 1000.0;
                }
                last_time = ev.time;
                has_last = true;

                if (acc_x == 0 && acc_y == 0) {
                    // No motion this frame, but flush any pending button/wheel
                    // events emitted above — otherwise they sit unsynced until
                    // the next motion event happens to flush them.
                    virtual_mouse_.sync();
                    continue;
                }

                double delta_ms;
                {
                    std::shared_lock lock(settings_mutex_);
                    delta_ms = input_.report_time(measured_ms);
                }

                process_event(acc_x, acc_y, delta_ms);
                acc_x = 0;
                acc_y = 0;
            }
        } // end drain loop
    } // end running_ loop
done:
    ;
}

void MouseDevice::process_event(int raw_x, int raw_y, double delta_ms) {
    int emit_x = raw_x;
    int emit_y = raw_y;
    bool report = false;
    MotionEvent event{};

    {
        std::shared_lock lock(settings_mutex_);
        if (input_.enabled) {
            vec2d in_out{static_cast<double>(raw_x),
                         static_cast<double>(raw_y)};
            modifier_.modify(in_out, speed_proc_, settings_, input_.dpi_factor, delta_ms);

            const double x = in_out.x + frac_x_;
            const double y = in_out.y + frac_y_;

            // Pass the raw input through rather than let a NaN or overflow
            // reach the cursor and stick in the carry (false for NaN)
            if (std::fabs(x) < INT_MAX && std::fabs(y) < INT_MAX) {
                emit_x = static_cast<int>(x);
                emit_y = static_cast<int>(y);
                frac_x_ = x - emit_x;
                frac_y_ = y - emit_y;
            }
        }
        report = report_motion_;
        event = {raw_x, raw_y, emit_x, emit_y, delta_ms, input_.dpi_factor, normalized_};
    }

    if (emit_x || emit_y)
        virtual_mouse_.emit_motion(emit_x, emit_y);

    if (report && event_cb_) event_cb_(event);
}

} // namespace rawaccel_linux
