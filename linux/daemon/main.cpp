#include "DeviceManager.hpp"
#include "DeviceResolver.hpp"
#include "IpcServer.hpp"
#include "SettingsLoader.hpp"
#include "ipc_protocol.hpp"
#include "rawaccel-version.h"

#include <atomic>
#include <csignal>
#include <clocale>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <fcntl.h>
#include <unistd.h>
#include <sys/inotify.h>
#include <sys/stat.h>

static constexpr const char* SETTINGS_DIR  = "/etc/rawaccel";
static constexpr const char* SETTINGS_FILE = "settings.json";
static constexpr const char* SETTINGS_PATH = "/etc/rawaccel/settings.json";

static std::atomic<bool> g_running{true};

static void on_signal(int) {
    g_running = false;
}

static const char* USAGE =
    "Usage: rawacceld [OPTION]\n"
    "Mouse acceleration daemon (Linux port of Raw Accel).\n"
    "Runs as root; normally started via 'systemctl start rawaccel'.\n"
    "\n"
    "Options:\n"
    "  -h, --help     print this help and exit\n"
    "  -v, --version  print version and exit\n";

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--version") == 0 || strcmp(argv[i], "-v") == 0) {
            printf("rawacceld %s-linux\n", RA_VER_STRING);
            return 0;
        }
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("%s", USAGE);
            return 0;
        }
        fprintf(stderr, "rawacceld: unknown option '%s'\n%s", argv[i], USAGE);
        return 1;
    }

    if (geteuid() != 0) {
        fprintf(stderr, "rawacceld: must run as root\n");
        return 1;
    }

    // stdout is block-buffered under systemd, which would hold messages back until exit
    setvbuf(stdout, nullptr, _IOLBF, 0);

    // Settings are UTF-8, but the service usually starts without a locale set
    if (!std::setlocale(LC_CTYPE, "C.UTF-8")) std::setlocale(LC_CTYPE, "");
    signal(SIGPIPE, SIG_IGN);
    signal(SIGTERM, on_signal);
    signal(SIGINT,  on_signal);

    // Create settings directory
    mkdir(SETTINGS_DIR, 0755);

    // Load initial settings
    rawaccel_linux::LoadedSettings settings;
    try {
        settings = rawaccel_linux::load_settings_file(SETTINGS_PATH);
        printf("rawacceld: loaded settings from %s\n", SETTINGS_PATH);
    } catch (const std::exception& e) {
        fprintf(stderr, "rawacceld: bad settings (%s), using defaults\n", e.what());
    }

    // Save defaults if no file exists
    {
        if (access(SETTINGS_PATH, F_OK) != 0) {
            try {
                rawaccel_linux::save_settings_file(SETTINGS_PATH, settings);
            } catch (...) {}
        }
    }

    // What is in effect and what is saved differ after a reset from the GUI,
    // which turns acceleration off until the next apply or restart
    std::mutex settings_mutex;
    rawaccel_linux::LoadedSettings active_settings = settings;
    rawaccel_linux::LoadedSettings saved_settings  = settings;

    // The IPC server is created after the devices it reports on, so events go through this
    std::atomic<rawaccel_linux::IpcServer*> ipc_ptr{nullptr};

    rawaccel_linux::DeviceManager device_manager(
        [&ipc_ptr](const rawaccel_linux::MotionEvent& ev) {
            auto* ipc = ipc_ptr.load(std::memory_order_acquire);
            if (!ipc || !ipc->has_subscribers()) return;
            ipc->broadcast({{"type", "EVENT"},
                            {"x", ev.in_x}, {"y", ev.in_y},
                            {"out_x", ev.out_x}, {"out_y", ev.out_y},
                            {"time_ms", ev.time_ms},
                            {"dpi_factor", ev.dpi_factor},
                            {"normalized", ev.normalized}});
        },
        [&ipc_ptr] {
            if (auto* ipc = ipc_ptr.load(std::memory_order_acquire))
                ipc->broadcast({{"type", "DEVICES"}});
        });
    device_manager.apply_settings(settings);

    printf("rawacceld: managing %d mouse device(s)\n", device_manager.mouse_count());

    rawaccel_linux::IpcHandlers handlers;
    handlers.write = [&](const rawaccel_linux::LoadedSettings& s) {
        {
            std::lock_guard lock(settings_mutex);
            active_settings = saved_settings = s;
        }
        device_manager.apply_settings(s);
        try {
            rawaccel_linux::save_settings_file(SETTINGS_PATH, s);
        } catch (const std::exception& e) {
            fprintf(stderr, "rawacceld: cannot save settings: %s\n", e.what());
        }
        printf("rawacceld: settings updated via IPC\n");
    };
    handlers.reset = [&] {
        auto defaults = rawaccel_linux::settings_from_json("{}");
        {
            std::lock_guard lock(settings_mutex);
            active_settings = defaults;
        }
        device_manager.apply_settings(defaults);
        printf("rawacceld: acceleration turned off via IPC\n");
    };
    handlers.active = [&] {
        std::lock_guard lock(settings_mutex);
        return active_settings;
    };
    handlers.saved = [&] {
        std::lock_guard lock(settings_mutex);
        return saved_settings;
    };
    handlers.devices = [&] {
        auto list = nlohmann::json::array();
        for (const auto& dev : device_manager.connected_devices())
            list.push_back({{"name", dev.name},
                            {"id", rawaccel_linux::make_device_id(dev.vendor, dev.product)}});
        return list;
    };
    rawaccel_linux::IpcServer ipc_server(handlers);

    ipc_ptr.store(&ipc_server, std::memory_order_release);
    printf("rawacceld: listening on %s\n", rawaccel_ipc::SOCKET_PATH);

    // Watch the directory for live reload: editors that save by renaming a new
    // file into place would silently drop a watch on the file itself
    int inotify_fd = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
    int inotify_wd = -1;
    if (inotify_fd >= 0)
        inotify_wd = inotify_add_watch(inotify_fd, SETTINGS_DIR, IN_CLOSE_WRITE | IN_MOVED_TO);

    // Main loop — wait for settings file changes or signals
    char inotify_buf[4096] __attribute__((aligned(__alignof__(struct inotify_event))));

    while (g_running) {
        fd_set fds;
        FD_ZERO(&fds);
        if (inotify_fd >= 0) FD_SET(inotify_fd, &fds);

        struct timeval tv{1, 0};
        int n = (inotify_fd >= 0)
                ? select(inotify_fd + 1, &fds, nullptr, nullptr, &tv)
                : (usleep(200000), 0);

        if (n > 0 && inotify_fd >= 0 && FD_ISSET(inotify_fd, &fds)) {
            ssize_t len = read(inotify_fd, inotify_buf, sizeof(inotify_buf));
            bool changed = false;
            for (char* p = inotify_buf; len > 0 && p < inotify_buf + len; ) {
                auto* ev = reinterpret_cast<struct inotify_event*>(p);
                if (ev->len > 0 && strcmp(ev->name, SETTINGS_FILE) == 0) changed = true;
                p += sizeof(struct inotify_event) + ev->len;
            }
            if (!changed) continue;

            try {
                auto s = rawaccel_linux::load_settings_file(SETTINGS_PATH);
                {
                    std::lock_guard lock(settings_mutex);
                    active_settings = saved_settings = s;
                }
                device_manager.apply_settings(s);
                printf("rawacceld: reloaded settings from file\n");
            } catch (const std::exception& e) {
                fprintf(stderr, "rawacceld: settings reload failed: %s\n", e.what());
            }
        }
    }

    ipc_ptr.store(nullptr, std::memory_order_release);
    if (inotify_wd >= 0) inotify_rm_watch(inotify_fd, inotify_wd);
    if (inotify_fd >= 0) close(inotify_fd);

    printf("rawacceld: exiting\n");
    return 0;
}
