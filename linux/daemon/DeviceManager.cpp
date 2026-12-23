#include "DeviceManager.hpp"
#include "DeviceResolver.hpp"

#include <chrono>
#include <cstring>
#include <set>
#include <stdexcept>
#include <fcntl.h>
#include <unistd.h>
#include <glob.h>
#include <sys/inotify.h>
#include <linux/input.h>

#include <libevdev/libevdev.h>

namespace rawaccel_linux {

DeviceManager::DeviceManager(EventCallback event_cb, std::function<void()> on_change)
    : event_cb_(std::move(event_cb))
    , on_change_(std::move(on_change))
{
    virtual_mouse_ = std::make_unique<VirtualMouse>("rawaccel");

    enumerate_devices();

    // Watch /dev/input for hotplug
    inotify_fd_ = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
    if (inotify_fd_ >= 0) {
        inotify_wd_ = inotify_add_watch(inotify_fd_, "/dev/input",
                                         IN_CREATE | IN_DELETE | IN_ATTRIB);
        running_ = true;
        hotplug_thread_ = std::thread(&DeviceManager::run_hotplug_loop, this);
    }
}

DeviceManager::~DeviceManager() {
    running_ = false;
    if (hotplug_thread_.joinable()) hotplug_thread_.join();
    if (inotify_wd_ >= 0) inotify_rm_watch(inotify_fd_, inotify_wd_);
    if (inotify_fd_ >= 0) close(inotify_fd_);

    // Stop all devices before destroying virtual mouse
    std::lock_guard lock(devices_mutex_);
    devices_.clear();
}

void DeviceManager::apply_settings(const LoadedSettings& s) {
    {
        std::lock_guard lock(settings_mutex_);
        current_settings_ = s;
    }

    std::lock_guard lock(devices_mutex_);
    for (auto& [path, dev] : devices_) {
        if (dev) configure(*dev, s);
    }
}

int DeviceManager::mouse_count() const {
    std::lock_guard lock(devices_mutex_);
    return static_cast<int>(devices_.size());
}

std::vector<ConnectedDevice> DeviceManager::connected_devices() const {
    std::lock_guard lock(devices_mutex_);
    std::vector<ConnectedDevice> out;
    for (const auto& [path, dev] : devices_)
        out.push_back({dev->device_name(), dev->vendor_id(), dev->product_id()});
    return out;
}

void DeviceManager::enumerate_devices() {
    glob_t g{};
    if (glob("/dev/input/event*", GLOB_NOSORT, nullptr, &g) == 0) {
        for (size_t i = 0; i < g.gl_pathc; ++i)
            add_device(g.gl_pathv[i]);
    }
    globfree(&g);
}

void DeviceManager::add_device(const std::string& path) {
    auto dev = std::make_unique<MouseDevice>(path, *virtual_mouse_, event_cb_);
    if (!dev->is_mouse()) return;

    {
        std::lock_guard lock(settings_mutex_);
        configure(*dev, current_settings_);
    }

    std::lock_guard lock(devices_mutex_);
    devices_[path] = std::move(dev);
}

void DeviceManager::remove_device(const std::string& path) {
    std::lock_guard lock(devices_mutex_);
    devices_.erase(path);
}

void DeviceManager::run_hotplug_loop() {
    char buf[4096] __attribute__((aligned(__alignof__(struct inotify_event))));
    bool pending = false;
    std::chrono::steady_clock::time_point settle_deadline;

    while (running_) {
        // If there are pending hotplug events, use a short timeout timed to the
        // settle deadline; otherwise sleep up to 1 s waiting for the next event.
        struct timeval tv{1, 0};
        if (pending) {
            auto now = std::chrono::steady_clock::now();
            if (now >= settle_deadline) {
                reenumerate_all();
                pending = false;
                continue;
            }
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                          settle_deadline - now).count();
            tv = {0, static_cast<suseconds_t>(ms * 1000)};
        }

        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(inotify_fd_, &fds);
        int ready = select(inotify_fd_ + 1, &fds, nullptr, nullptr, &tv);

        if (ready <= 0) {
            if (pending) {
                reenumerate_all();
                pending = false;
            }
            continue;
        }

        ssize_t len = read(inotify_fd_, buf, sizeof(buf));
        if (len <= 0) continue;

        for (char* p = buf; p < buf + len; ) {
            auto* ev = reinterpret_cast<struct inotify_event*>(p);
            if (ev->len > 0) {
                std::string name(ev->name);
                if (name.substr(0, 5) == "event") {
                    // Extend (or start) the settle window on every relevant event.
                    // This debounces udev bursts that occur during package updates.
                    pending = true;
                    settle_deadline = std::chrono::steady_clock::now()
                                    + std::chrono::milliseconds(300);
                }
            }
            p += sizeof(struct inotify_event) + ev->len;
        }
    }
}

void DeviceManager::reenumerate_all() {
    // Snapshot what the kernel currently exposes
    glob_t g{};
    std::set<std::string> fs_paths;
    if (glob("/dev/input/event*", GLOB_NOSORT, nullptr, &g) == 0) {
        for (size_t i = 0; i < g.gl_pathc; ++i)
            fs_paths.insert(g.gl_pathv[i]);
    }
    globfree(&g);

    // Drop tracked devices whose node no longer exists
    {
        std::lock_guard lock(devices_mutex_);
        for (auto it = devices_.begin(); it != devices_.end(); ) {
            if (!fs_paths.count(it->first))
                it = devices_.erase(it);
            else
                ++it;
        }
    }

    // Add any node not yet tracked (covers re-numbered devices and new arrivals)
    for (const auto& path : fs_paths) {
        {
            std::lock_guard lock(devices_mutex_);
            if (devices_.count(path)) continue;
        }
        add_device(path);
    }

    fprintf(stderr, "rawacceld: hotplug re-enumerate: %d mouse(s) active\n",
            mouse_count());
    if (on_change_) on_change_();
}

void DeviceManager::configure(MouseDevice& dev, const LoadedSettings& s) const {
    const auto name = dev.device_name();
    const auto resolved = resolve_device(s, name, dev.vendor_id(), dev.product_id());
    // The GUI charts show the first profile, so only its mice belong on them
    const bool charted = !resolved.config.disable && resolved.modifier == &s.profiles.front();
    dev.update_settings(*resolved.modifier, resolved.config, charted);

    // The name and id are what a "devices" entry needs to target this mouse
    fprintf(stderr, "rawacceld: '%s' (VID_%04X&PID_%04X) using profile '%s'\n",
            name.c_str(), dev.vendor_id(), dev.product_id(),
            wchar_to_utf8(resolved.modifier->prof.name).c_str());
}

} // namespace rawaccel_linux
