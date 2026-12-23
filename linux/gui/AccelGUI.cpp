#include "AccelGUI.hpp"

#include "daemon/SettingsLoader.hpp"

#include <algorithm>
#include <stdexcept>

using rawaccel::NORMALIZED_DPI;

AccelGUI::AccelGUI(const SettingsForm& form, AccelCharts* charts, QObject* parent,
                   const QString& socket_path)
    : QObject(parent), form_(form), charts_(charts)
{
    ipc_client_ = new IpcClient(this, socket_path);
    connect(ipc_client_, &IpcClient::mouseEventReceived, this, &AccelGUI::onMouseEvent);
    connect(ipc_client_, &IpcClient::connectionChanged, this, &AccelGUI::onConnectionChanged);
    connect(ipc_client_, &IpcClient::devicesChanged, this, [this] {
        DaemonState state;
        if (!ipc_client_->readState(state)) return;
        refreshDevices(state.devices);
        showConnectedStatus();
    });
}

void AccelGUI::initialize(bool apply_saved) {
    DaemonState state;
    if (ipc_client_->readState(state)) {
        user_json_ = state.saved;
        refreshDevices(state.devices);
        setActive(state.settings);
        if (apply_saved && state.settings != state.saved) activate(user_json_);
    } else {
        nlohmann::json saved = SettingsManager::loadJson(SettingsManager::SYSTEM_SETTINGS);
        if (!saved.is_object()) saved = SettingsManager::loadJson(SettingsManager::userCachePath());
        if (!saved.is_object()) saved = nlohmann::json::object();
        user_json_ = saved;
        setActive(saved);
    }
    ipc_client_->startSubscription();
}

rawaccel::modifier_settings AccelGUI::settingsFromForm() const {
    rawaccel::modifier_settings ms{};
    auto& prof = ms.prof;

    prof.output_dpi          = form_.sensitivity->value() * NORMALIZED_DPI;
    prof.yx_output_dpi_ratio = form_.yx_ratio->value();
    prof.degrees_rotation    = form_.rotation->value();
    prof.degrees_snap        = form_.snap->value();
    prof.speed_max           = form_.speed_cap->value();
    prof.domain_weights      = {form_.domain->x(), form_.domain->y()};
    prof.range_weights       = {form_.range->x(), form_.range->y()};

    auto& speed = prof.speed_processor_args;
    speed.whole   = form_.whole->isChecked();
    speed.lp_norm = speed.whole ? form_.lp_norm->value() : 2;

    form_.panel_x->fillArgs(prof.accel_x);
    if (form_.xy_lock->isChecked())
        prof.accel_y = prof.accel_x;
    else if (speed.whole)
        prof.accel_y = active_.prof.accel_y; // not in use or on screen, so leave it alone
    else
        form_.panel_y->fillArgs(prof.accel_y);
    return ms;
}

void AccelGUI::apply() { applyWithDevices(user_json_); }

void AccelGUI::applyWithDevices(const nlohmann::json& user_settings) {
    try {
        activate(SettingsManager::profileToJson(settingsFromForm(), user_settings));
    } catch (const std::runtime_error& e) {
        emit badInput(QString::fromUtf8(e.what()));
    }
}

bool AccelGUI::activate(const nlohmann::json& settings) {
    // Checked here as well, to tell bad input from an unreachable daemon
    try {
        rawaccel_linux::settings_from_json(settings.dump());
    } catch (const std::exception& e) {
        emit badInput(QString::fromUtf8(e.what()));
        return false;
    }

    const std::string error = ipc_client_->writeSettings(settings);
    if (!error.empty()) {
        emit daemonError(QString::fromStdString(error));
        return false;
    }

    user_json_ = settings;
    setActive(settings);
    try {
        SettingsManager::saveJson(SettingsManager::userCachePath(), settings);
    } catch (const std::exception&) {
        // Only a fallback for when the daemon isn't running
    }
    return true;
}

void AccelGUI::reset() {
    const std::string error = ipc_client_->reset();
    if (!error.empty()) {
        emit daemonError(QString::fromStdString(error));
        return;
    }
    setActive(nlohmann::json::parse(
        rawaccel_linux::settings_to_json(rawaccel_linux::settings_from_json("{}"))));
}

void AccelGUI::setActive(const nlohmann::json& settings) {
    rawaccel::modifier_settings parsed{};
    try {
        parsed = SettingsManager::profileFromJson(settings);
    } catch (const std::exception&) {
        // A damaged settings file; only possible when the daemon isn't running
    }
    active_json_ = settings;
    active_      = parsed;
    showActiveValues();
    rescaleCharts();
}

void AccelGUI::showActiveValues() {
    const auto& prof  = active_.prof;
    const auto& speed = prof.speed_processor_args;

    form_.sensitivity->setActiveValue(prof.output_dpi / NORMALIZED_DPI);
    form_.yx_ratio->setActiveValue(prof.yx_output_dpi_ratio);
    form_.rotation->setActiveValue(prof.degrees_rotation);
    form_.snap->setActiveValue(prof.degrees_snap);
    form_.speed_cap->setActiveValue(prof.speed_max);

    form_.domain->setActiveValues(prof.domain_weights.x, prof.domain_weights.y);
    form_.range->setActiveValues(prof.range_weights.x, prof.range_weights.y);
    form_.lp_norm->setActiveValue(speed.lp_norm);

    form_.panel_x->setActiveValues(prof.accel_x);
    form_.panel_y->setActiveValues(prof.accel_y);
    form_.xy_lock->setChecked(SettingsManager::equivalent(prof.accel_x, prof.accel_y));
    (speed.whole ? form_.whole : form_.by_component)->setChecked(true);
}

void AccelGUI::rescaleCharts() {
    charts_->show(active_, form_.chart_dpi->value());
}

void AccelGUI::refreshDevices(const nlohmann::json& list) {
    devices_ = DeviceEntries::parseList(list);
    emit devicesChanged();
}

void AccelGUI::showConnectedStatus() {
    const int n = static_cast<int>(devices_.size());
    emit statusChanged(n == 1 ? QString("Connected to daemon — 1 mouse")
                              : QString("Connected to daemon — %1 mice").arg(n), false);
}

void AccelGUI::onConnectionChanged(bool connected) {
    if (!connected) {
        emit statusChanged("Daemon not running", true);
        return;
    }

    DaemonState state;
    if (ipc_client_->readState(state)) {
        refreshDevices(state.devices);
        user_json_ = state.saved;
        // After a restart the daemon may be using something else than what is
        // shown; otherwise leave the form alone, as it may have unapplied edits
        if (state.settings != active_json_) setActive(state.settings);
    }
    showConnectedStatus();
}

void AccelGUI::onMouseEvent(const MouseEvent& event) {
    if (event.time_ms <= 0) return;

    // Same limits as the Windows version, so pauses and bursts don't throw the dots off
    const double min_time = 0.8 * 1000 / form_.chart_poll_rate->value();
    const double time     = std::max(std::min(event.time_ms, 100.0), min_time);
    charts_->setLastMove(event.in_x * event.dpi_factor / time, event.in_y * event.dpi_factor / time);

    if (event.out_x != 0 || event.out_y != 0)
        emit lastMoveChanged(QString("Last (x, y): (%1, %2)%3")
                                 .arg(event.out_x).arg(event.out_y)
                                 .arg(event.normalized ? " (n)" : ""));
}
