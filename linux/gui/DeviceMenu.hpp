#pragma once

#include "DeviceEntries.hpp"

#include <QCheckBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QSpinBox>

// Dialog for per-mouse settings. Equivalent to C# DeviceMenuForm.
class DeviceMenu : public QDialog {
    Q_OBJECT
public:
    DeviceMenu(const nlohmann::json& settings, const std::vector<DeviceEntries::Device>& devices,
               QWidget* parent = nullptr);

    // Reloads the list after a mouse is connected or removed. Drops unapplied edits.
    void setDevices(const std::vector<DeviceEntries::Device>& devices);

    // The settings with the choices made here.
    nlohmann::json result() const;

    QListWidget* list() const          { return list_; }
    QCheckBox*   defaultDisable() const { return default_disable_; }
    QCheckBox*   overrideCheck() const { return override_; }
    QCheckBox*   disableCheck() const  { return disable_; }
    QSpinBox*    dpiSpin() const       { return dpi_; }
    QSpinBox*    rateSpin() const      { return rate_; }

private:
    nlohmann::json settings_;
    DeviceEntries::Config defaults_;
    std::vector<DeviceEntries::Item> items_;
    bool loading_ = false;

    QCheckBox*   default_disable_;
    QListWidget* list_;
    QWidget*     details_;
    QLineEdit*   id_text_;
    QCheckBox*   override_;
    QWidget*     overridden_;
    QCheckBox*   disable_;
    QSpinBox*    dpi_;
    QSpinBox*    rate_;

    void showSelected();
    void storeSelected();
};
