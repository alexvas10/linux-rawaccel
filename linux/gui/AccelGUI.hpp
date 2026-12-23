#pragma once

#include "shared/compat.hpp"
#include "rawaccel.hpp"
#include "AccelTypePanel.hpp"
#include "Charts/AccelCharts.hpp"
#include "DeviceEntries.hpp"
#include "IpcClient.hpp"
#include "Options/OptionWidget.hpp"
#include "SettingsManager.hpp"

#include <QCheckBox>
#include <QObject>

// The widgets that make up the settings form.
struct SettingsForm {
    OptionWidget*   sensitivity;
    LockableOption* yx_ratio;
    OptionWidget*   rotation;

    QCheckBox*      whole;
    QCheckBox*      by_component;
    OptionWidget*   lp_norm;
    OptionXYWidget* domain;
    OptionXYWidget* range;

    AccelTypePanel* panel_x;
    AccelTypePanel* panel_y;
    QCheckBox*      xy_lock;

    OptionWidget*   snap;
    OptionWidget*   speed_cap;

    NumberField*    chart_dpi;
    NumberField*    chart_poll_rate;
};

// Central coordinator between the form, the charts and the daemon.
// Equivalent to C# AccelGUI + SettingsManager + ApplyOptions.
//
// The charts and the "Current" column show the settings in effect. Edits only
// show up there once they are applied.
class AccelGUI : public QObject {
    Q_OBJECT
public:
    AccelGUI(const SettingsForm& form, AccelCharts* charts, QObject* parent = nullptr,
             const QString& socket_path = rawaccel_ipc::SOCKET_PATH);

    // Loads the settings from the daemon, or from the saved file if it isn't running.
    // With `apply_saved`, the saved settings are applied as well.
    void initialize(bool apply_saved);

    // Settings document as edited in the Device Menu; becomes current if applied.
    const nlohmann::json& userSettings() const { return user_json_; }
    const std::vector<DeviceEntries::Device>& devices() const { return devices_; }

    // The profile described by the form.
    // Throws std::runtime_error if the look up table text is invalid.
    rawaccel::modifier_settings settingsFromForm() const;

public slots:
    // Activates and saves the form. On failure nothing changes.
    void apply();
    void applyWithDevices(const nlohmann::json& user_settings);

    // Turns acceleration off. The saved settings are kept.
    void reset();

    void rescaleCharts();

signals:
    // Invalid settings were entered.
    void badInput(const QString& message);
    // The daemon couldn't be reached.
    void daemonError(const QString& message);
    void statusChanged(const QString& message, bool error);
    void lastMoveChanged(const QString& text);
    void devicesChanged();

private:
    SettingsForm form_;
    AccelCharts* charts_;
    IpcClient*   ipc_client_;

    // Equivalent to UserConfig and ActiveConfig in C# SettingsManager
    nlohmann::json user_json_;
    nlohmann::json active_json_;
    rawaccel::modifier_settings active_;
    std::vector<DeviceEntries::Device> devices_;

    void setActive(const nlohmann::json& settings);
    void showActiveValues();
    void refreshDevices(const nlohmann::json& list);
    void showConnectedStatus();
    // Returns whether the settings were accepted.
    bool activate(const nlohmann::json& settings);

    void onConnectionChanged(bool connected);
    void onMouseEvent(const MouseEvent& event);
};
