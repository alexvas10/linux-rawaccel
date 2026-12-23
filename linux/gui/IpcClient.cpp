#include "IpcClient.hpp"

#include <cstring>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

IpcClient::IpcClient(QObject* parent, const QString& socket_path)
    : QObject(parent), socket_path_(socket_path)
{
    reconnect_timer_ = new QTimer(this);
    reconnect_timer_->setInterval(5000);
    connect(reconnect_timer_, &QTimer::timeout, this, &IpcClient::tryConnect);

    sub_socket_ = new QLocalSocket(this);
    connect(sub_socket_, &QLocalSocket::readyRead,    this, &IpcClient::onSubDataReady);
    connect(sub_socket_, &QLocalSocket::disconnected, this, &IpcClient::onSubDisconnected);
}

IpcClient::~IpcClient() {
    stopSubscription();
}

bool IpcClient::isConnected() const {
    return sub_socket_->state() == QLocalSocket::ConnectedState;
}

bool IpcClient::do_request(const nlohmann::json& req, nlohmann::json& resp) {
    // Use a plain POSIX socket instead of QLocalSocket.
    // Qt's waitForConnected/waitForReadyRead internally call processEvents(),
    // which allows the reconnect timer and sub_socket_ disconnect signals to
    // fire reentrant mid-request — corrupting the status display. POSIX calls
    // block the thread directly without touching the Qt event loop.
    int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return false;

    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::strncpy(addr.sun_path, socket_path_.toLocal8Bit().constData(), sizeof(addr.sun_path) - 1);

    if (::connect(fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        ::close(fd); return false;
    }

    bool ok = true;
    try {
        rawaccel_ipc::ipc_send(fd, req);
        resp = rawaccel_ipc::ipc_recv(fd);
    } catch (const std::exception&) {
        ok = false;
    }
    ::close(fd);
    return ok;
}

bool IpcClient::readState(DaemonState& state) {
    nlohmann::json resp;
    if (!do_request({{"cmd", "READ"}}, resp) || !resp.contains("settings")) return false;
    state.settings = resp["settings"];
    state.saved    = resp.value("saved", state.settings);
    state.devices  = resp.value("devices", nlohmann::json::array());
    return true;
}

std::string IpcClient::writeSettings(const nlohmann::json& settings) {
    nlohmann::json req{{"cmd","WRITE"},{"settings",settings}}, resp;
    if (!do_request(req, resp)) return "Daemon not running";
    if (resp.value("type","") == "ERROR")
        return resp.value("message", "Unknown error");
    return {};
}

std::string IpcClient::reset() {
    nlohmann::json resp;
    if (!do_request({{"cmd", "RESET"}}, resp))
        return "The daemon did not respond. It may not be running, or it may be an older version.";
    return {};
}

void IpcClient::startSubscription() {
    if (subscribed_) return;
    subscribed_ = true;
    tryConnect();
    reconnect_timer_->start();
}

void IpcClient::stopSubscription() {
    subscribed_ = false;
    reconnect_timer_->stop();
    sub_socket_->disconnectFromServer();
}

void IpcClient::tryConnect() {
    if (sub_socket_->state() != QLocalSocket::UnconnectedState) return;

    sub_socket_->connectToServer(socket_path_);
    if (!sub_socket_->waitForConnected(500)) {
        emit connectionChanged(false);
        return;
    }

    // Send SUBSCRIBE command
    std::string body = R"({"cmd":"SUBSCRIBE"})";
    uint32_t len = static_cast<uint32_t>(body.size());
    uint8_t hdr[4] = {uint8_t(len),uint8_t(len>>8),uint8_t(len>>16),uint8_t(len>>24)};
    sub_socket_->write(reinterpret_cast<const char*>(hdr), 4);
    sub_socket_->write(body.data(), body.size());
    sub_socket_->flush();

    emit connectionChanged(true);
}

void IpcClient::onSubDataReady() {
    sub_buf_ += sub_socket_->readAll();

    while (sub_buf_.size() >= 4) {
        uint32_t len = static_cast<uint8_t>(sub_buf_[0])
                     | (static_cast<uint8_t>(sub_buf_[1]) << 8)
                     | (static_cast<uint8_t>(sub_buf_[2]) << 16)
                     | (static_cast<uint8_t>(sub_buf_[3]) << 24);

        if (static_cast<uint32_t>(sub_buf_.size()) < 4 + len) break;

        QByteArray body = sub_buf_.mid(4, len);
        sub_buf_.remove(0, 4 + len);

        try {
            auto msg = nlohmann::json::parse(body.constData(), body.constData() + body.size());
            const std::string type = msg.value("type", "");
            if (type == "EVENT") {
                const double x = msg.value("x", 0.0), y = msg.value("y", 0.0);
                emit mouseEventReceived({x, y, msg.value("out_x", x), msg.value("out_y", y),
                                         msg.value("time_ms", 1.0), msg.value("dpi_factor", 1.0),
                                         msg.value("normalized", false)});
            } else if (type == "DEVICES") {
                emit devicesChanged();
            }
        } catch (...) {}
    }
}

void IpcClient::onSubDisconnected() {
    sub_buf_.clear();
    emit connectionChanged(false);
    // Reconnect quickly rather than waiting for the next timer tick (up to 5 s).
    if (subscribed_)
        QTimer::singleShot(300, this, &IpcClient::tryConnect);
}
