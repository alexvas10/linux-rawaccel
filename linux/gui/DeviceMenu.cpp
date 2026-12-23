#include "DeviceMenu.hpp"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QVBoxLayout>

DeviceMenu::DeviceMenu(const nlohmann::json& settings,
                       const std::vector<DeviceEntries::Device>& devices, QWidget* parent)
    : QDialog(parent), settings_(settings), defaults_(DeviceEntries::defaultConfig(settings))
{
    setWindowTitle("Devices");
    setFixedSize(560, 320);

    default_disable_ = new QCheckBox("Disable by default", this);
    default_disable_->setChecked(defaults_.disable);

    list_ = new QListWidget(this);

    details_ = new QWidget(this);
    id_text_ = new QLineEdit(details_);
    id_text_->setReadOnly(true);
    id_text_->setAlignment(Qt::AlignCenter);
    id_text_->setToolTip("Device ID");
    override_ = new QCheckBox(details_);

    overridden_ = new QWidget(details_);
    disable_ = new QCheckBox(overridden_);
    auto make_spin = [this](const QString& tip) {
        auto* spin = new QSpinBox(overridden_);
        spin->setRange(0, 999999);
        spin->setToolTip(tip);
        return spin;
    };
    dpi_  = make_spin("Normalizes sensitivity and input speed to 1000 DPI");
    rate_ = make_spin("Keep at 0 for automatic adjustment");

    auto* override_form = new QFormLayout;
    auto* override_label = new QLabel("Override defaults:", details_);
    override_form->addRow(override_label, override_);
    auto* config_form = new QFormLayout(overridden_);
    config_form->setContentsMargins(0, 0, 0, 0);
    auto add_row = [&](const QString& text, QWidget* control) {
        auto* label = new QLabel(text, overridden_);
        label->setMinimumWidth(override_label->sizeHint().width()); // one column with the above
        label->setToolTip(control->toolTip());
        config_form->addRow(label, control);
    };
    add_row("Disable:", disable_);
    add_row("DPI:", dpi_);
    add_row("Polling rate:", rate_);

    auto* details_layout = new QVBoxLayout(details_);
    details_layout->setContentsMargins(0, 0, 0, 0);
    details_layout->addWidget(id_text_);
    details_layout->addLayout(override_form);
    details_layout->addWidget(overridden_);
    details_layout->addStretch();

    // Keeps the list from widening while no device is selected
    auto policy = details_->sizePolicy();
    policy.setRetainSizeWhenHidden(true);
    details_->setSizePolicy(policy);

    auto* middle = new QHBoxLayout;
    middle->addWidget(list_, 1);
    middle->addWidget(details_, 1);

    auto* buttons = new QDialogButtonBox(this);
    buttons->addButton("Apply", QDialogButtonBox::AcceptRole);
    buttons->addButton("Cancel", QDialogButtonBox::RejectRole);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* vl = new QVBoxLayout(this);
    vl->addWidget(default_disable_);
    vl->addLayout(middle, 1);
    vl->addWidget(buttons);

    connect(list_, &QListWidget::currentRowChanged, this, &DeviceMenu::showSelected);
    connect(default_disable_, &QCheckBox::toggled, this, [this](bool on) {
        defaults_.disable = on;
        showSelected();
    });
    connect(override_, &QCheckBox::toggled, this, [this] {
        if (loading_) return;
        storeSelected();
        showSelected();
    });
    connect(disable_, &QCheckBox::toggled, this, &DeviceMenu::storeSelected);
    connect(dpi_, QOverload<int>::of(&QSpinBox::valueChanged), this, &DeviceMenu::storeSelected);
    connect(rate_, QOverload<int>::of(&QSpinBox::valueChanged), this, &DeviceMenu::storeSelected);

    setDevices(devices);
}

void DeviceMenu::setDevices(const std::vector<DeviceEntries::Device>& devices) {
    loading_ = true;
    items_ = DeviceEntries::makeItems(settings_, devices);
    list_->clear();
    for (const auto& item : items_)
        list_->addItem(QString::fromStdString(item.device.name.empty() ? item.device.id
                                                                       : item.device.name));
    list_->setCurrentRow(-1);
    loading_ = false;
    showSelected();
}

void DeviceMenu::showSelected() {
    const int row = list_->currentRow();
    const bool any = row >= 0 && row < static_cast<int>(items_.size());
    details_->setVisible(any);
    if (!any) return;

    loading_ = true;
    const auto& item = items_[row];
    const auto& config = item.override_default ? item.config : defaults_;
    id_text_->setText(QString::fromStdString(item.device.id));
    override_->setChecked(item.override_default);
    disable_->setChecked(config.disable);
    dpi_->setValue(config.dpi);
    rate_->setValue(config.polling_rate);
    overridden_->setEnabled(item.override_default);
    loading_ = false;
}

void DeviceMenu::storeSelected() {
    const int row = list_->currentRow();
    if (loading_ || row < 0 || row >= static_cast<int>(items_.size())) return;

    auto& item = items_[row];
    item.override_default = override_->isChecked();
    item.config = item.override_default
        ? DeviceEntries::Config{disable_->isChecked(), dpi_->value(), rate_->value()}
        : defaults_;
}

nlohmann::json DeviceMenu::result() const {
    return DeviceEntries::submit(settings_, defaults_.disable, items_);
}
