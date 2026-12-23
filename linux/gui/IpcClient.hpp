#pragma once

#include <QObject>
#include <QLocalSocket>
#include <QTimer>
#include <nlohmann/json.hpp>
#include <string>
#include "shared/ipc_protocol.hpp"

struct MouseEvent {
    double in_x, in_y;    // before acceleration
    double out_x, out_y;  // after acceleration
    double time_ms;
    double dpi_factor;
    bool   normalized;
};

// What the daemon reports about itself.
struct DaemonState {
    nlohmann::json settings; // in effect
    nlohmann::json saved;    // saved; differs from `settings` after a reset
    nlohmann::json devices;  // connected mice
};

// Qt-based Unix socket client to the rawacceld daemon.
// Equivalent to the C# DriverConfig.GetActive() / Activate() / events.
class IpcClient : public QObject {
    Q_OBJECT
public:
    explicit IpcClient(QObject* parent = nullptr,
                       const QString& socket_path = rawaccel_ipc::SOCKET_PATH);
    ~IpcClient() override;

    bool isConnected() const;

    // Synchronous: send READ. Returns false if the daemon can't be reached.
    bool readState(DaemonState& state);

    // Synchronous: send WRITE with settings JSON.
    // Returns error string or empty string on success.
    std::string writeSettings(const nlohmann::json& settings);

    // Synchronous: turn acceleration off, keeping the saved settings.
    // Returns error string or empty string on success.
    std::string reset();

    // Start streaming mouse events (SUBSCRIBE).
    void startSubscription();
    void stopSubscription();

signals:
    void mouseEventReceived(const MouseEvent& event);
    void devicesChanged();
    void connectionChanged(bool connected);

private slots:
    void tryConnect();
    void onSubDataReady();
    void onSubDisconnected();

private:
    QLocalSocket* sub_socket_ = nullptr;
    QTimer*       reconnect_timer_;
    bool          subscribed_ = false;
    QByteArray    sub_buf_;
    QString       socket_path_;

    bool do_request(const nlohmann::json& req, nlohmann::json& resp);
};
