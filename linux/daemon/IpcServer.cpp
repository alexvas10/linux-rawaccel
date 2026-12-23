#include "IpcServer.hpp"
#include "ipc_protocol.hpp"

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <algorithm>
#include <fcntl.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <grp.h>

namespace rawaccel_linux {

IpcServer::IpcServer(IpcHandlers handlers, std::string socket_path)
    : handlers_(std::move(handlers))
    , socket_path_(std::move(socket_path))
{
    unlink(socket_path_.c_str());

    server_fd_ = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (server_fd_ < 0)
        throw std::runtime_error("Cannot create IPC socket");

    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, socket_path_.c_str(), sizeof(addr.sun_path) - 1);

    if (bind(server_fd_, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0)
        throw std::runtime_error("Cannot bind IPC socket");

    // Permissions: group 'input' can connect
    chmod(socket_path_.c_str(), 0660);
    struct group* grp = getgrnam("input");
    if (grp) chown(socket_path_.c_str(), 0, grp->gr_gid);

    if (listen(server_fd_, 16) < 0)
        throw std::runtime_error("Cannot listen on IPC socket");

    running_ = true;
    accept_thread_ = std::thread(&IpcServer::run_accept_loop, this);
}

IpcServer::~IpcServer() {
    running_ = false;
    shutdown(server_fd_, SHUT_RDWR);
    close(server_fd_);
    if (accept_thread_.joinable()) accept_thread_.join();

    std::lock_guard lock(subscribers_mutex_);
    for (int fd : subscriber_fds_) close(fd);
    subscriber_fds_.clear();

    unlink(socket_path_.c_str());
}

bool IpcServer::has_subscribers() const {
    std::lock_guard lock(subscribers_mutex_);
    return !subscriber_fds_.empty();
}

void IpcServer::broadcast(const nlohmann::json& msg) {
    std::string body = msg.dump();
    uint32_t len = static_cast<uint32_t>(body.size());
    // Header and body go out in one send, so a full buffer drops the whole event
    // instead of leaving the subscriber with a header and no body
    std::string frame;
    for (int shift : {0, 8, 16, 24}) frame += static_cast<char>((len >> shift) & 0xFF);
    frame += body;

    std::vector<int> dead;
    {
        std::lock_guard lock(subscribers_mutex_);
        for (int fd : subscriber_fds_) {
            // Non-blocking: if the GUI's receive buffer is full, drop this event
            // rather than stalling the daemon's per-device thread.
            ssize_t r = send(fd, frame.data(), frame.size(), MSG_NOSIGNAL | MSG_DONTWAIT);
            if (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
                dead.push_back(fd); // real error (EPIPE, ECONNRESET) — subscriber gone
        }
        for (int fd : dead) {
            close(fd);
            subscriber_fds_.erase(std::remove(subscriber_fds_.begin(),
                                               subscriber_fds_.end(), fd),
                                   subscriber_fds_.end());
        }
    }
}

void IpcServer::run_accept_loop() {
    while (running_) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(server_fd_, &fds);
        struct timeval tv{1, 0};
        if (select(server_fd_ + 1, &fds, nullptr, nullptr, &tv) <= 0) continue;

        int client = accept4(server_fd_, nullptr, nullptr, SOCK_CLOEXEC);
        if (client < 0) continue;

        // Handle each client in a detached thread
        std::thread([this, client]{ handle_client(client); }).detach();
    }
}

void IpcServer::handle_client(int fd) {
    try {
        auto msg = rawaccel_ipc::ipc_recv(fd);
        std::string cmd = msg.value("cmd", "");

        if (cmd == "READ") {
            nlohmann::json resp;
            resp["type"]     = "SETTINGS";
            resp["settings"] = nlohmann::json::parse(settings_to_json(handlers_.active()));
            resp["saved"]    = nlohmann::json::parse(settings_to_json(handlers_.saved()));
            resp["devices"]  = handlers_.devices();
            resp["active_devices"] = resp["devices"].size();
            rawaccel_ipc::ipc_send(fd, resp);
            close(fd);

        } else if (cmd == "WRITE") {
            try {
                auto j = msg["settings"].dump();
                auto s = settings_from_json(j);
                handlers_.write(s);

                nlohmann::json resp;
                resp["type"]     = "SETTINGS";
                resp["settings"] = msg["settings"];
                rawaccel_ipc::ipc_send(fd, resp);
            } catch (const std::exception& e) {
                nlohmann::json resp;
                resp["type"]    = "ERROR";
                resp["message"] = e.what();
                rawaccel_ipc::ipc_send(fd, resp);
            }
            close(fd);

        } else if (cmd == "RESET") {
            handlers_.reset();
            rawaccel_ipc::ipc_send(fd, {{"type", "OK"}});
            close(fd);

        } else if (cmd == "SUBSCRIBE") {
            add_subscriber(fd);
            // fd stays open; closed on disconnect or daemon shutdown
        } else {
            close(fd);
        }
    } catch (...) {
        close(fd);
    }
}

void IpcServer::add_subscriber(int fd) {
    std::lock_guard lock(subscribers_mutex_);
    subscriber_fds_.push_back(fd);
}

void IpcServer::remove_subscriber(int fd) {
    std::lock_guard lock(subscribers_mutex_);
    subscriber_fds_.erase(std::remove(subscriber_fds_.begin(),
                                       subscriber_fds_.end(), fd),
                           subscriber_fds_.end());
    close(fd);
}

} // namespace rawaccel_linux
