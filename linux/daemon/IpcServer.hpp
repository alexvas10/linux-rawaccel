#pragma once

#include "SettingsLoader.hpp"
#include "ipc_protocol.hpp"

#include <atomic>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace rawaccel_linux {

struct IpcHandlers {
    // A client sent new settings: activate and save them.
    std::function<void(const LoadedSettings&)> write;
    // Turn acceleration off without touching the saved settings.
    std::function<void()> reset;
    // The settings in effect, and the ones that were last saved.
    std::function<LoadedSettings()> active;
    std::function<LoadedSettings()> saved;
    // Connected mice as [{"name": ..., "id": ...}].
    std::function<nlohmann::json()> devices;
};

class IpcServer {
public:
    explicit IpcServer(IpcHandlers handlers,
                       std::string socket_path = rawaccel_ipc::SOCKET_PATH);
    ~IpcServer();

    IpcServer(const IpcServer&) = delete;
    IpcServer& operator=(const IpcServer&) = delete;

    // Send a message to all SUBSCRIBE clients.
    void broadcast(const nlohmann::json& msg);
    bool has_subscribers() const;

private:
    int server_fd_ = -1;
    IpcHandlers handlers_;
    std::string socket_path_;

    std::thread accept_thread_;
    std::atomic<bool> running_{false};

    mutable std::mutex subscribers_mutex_;
    std::vector<int> subscriber_fds_;

    void run_accept_loop();
    void handle_client(int client_fd);
    void add_subscriber(int fd);
    void remove_subscriber(int fd);
};

} // namespace rawaccel_linux
