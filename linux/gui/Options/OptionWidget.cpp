#include "Options/OptionWidget.hpp"

#include <QHBoxLayout>

QLabel* makeActiveLabel(QWidget* parent) {
    auto* label = new QLabel(parent);
    label->setFixedWidth(OptionColumns::ACTIVE);
    label->setAlignment(Qt::AlignCenter);
    return label;
}

QString formatActive(double v) { return NumberField::format(v, 6); }

static QHBoxLayout* makeRow(QWidget* row, const QString& name) {
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    auto* label = new QLabel(name, row);
    label->setFixedWidth(OptionColumns::LABEL);
    label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    layout->addWidget(label);
    return layout;
}

OptionWidget::OptionWidget(const QString& label, QWidget* parent) : QWidget(parent) {
    auto* layout = makeRow(this, label);

    field_ = new NumberField;
    field_->setFixedWidth(OptionColumns::FIELD);
    active_label_ = makeActiveLabel(this);

    layout->addWidget(field_);
    layout->addWidget(active_label_);
    layout->addStretch();
}

void OptionWidget::setActiveValue(double v) {
    active_label_->setText(formatActive(v));
    field_->setDefault(v);
}

OptionXYWidget::OptionXYWidget(const QString& label, QWidget* parent) : QWidget(parent) {
    auto* layout = makeRow(this, label);

    x_ = new NumberField(1);
    y_ = new NumberField(1);
    for (auto* field : {x_, y_}) {
        field->setFixedWidth((OptionColumns::FIELD - 4) / 2);
        field->setMaxDecimals(3);
        layout->addWidget(field);
    }
    active_label_ = makeActiveLabel(this);
    layout->addWidget(active_label_);
    layout->addStretch();
}

void OptionXYWidget::setActiveValues(double x, double y) {
    x_->setDefault(x);
    y_->setDefault(y);
    active_label_->setText(NumberField::format(x, 3) + "  " + NumberField::format(y, 3));
}

LockableOption::LockableOption(const QString& label, double locked_value, QWidget* parent)
    : QWidget(parent), locked_value_(locked_value)
{
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    option_ = new OptionWidget(label, this);
    lock_   = new QCheckBox(this);
    lock_->setToolTip(QString("Keep at %1").arg(locked_value));

    // Centers the lock under its column heading
    auto* cell = new QWidget(this);
    cell->setFixedWidth(OptionColumns::LOCK);
    auto* cell_layout = new QHBoxLayout(cell);
    cell_layout->setContentsMargins(0, 0, 0, 0);
    cell_layout->addWidget(lock_, 0, Qt::AlignCenter);

    layout->addWidget(option_);
    layout->addWidget(cell);
    layout->addStretch();

    connect(lock_, &QCheckBox::toggled, this,
            [this](bool locked) { option_->setAvailable(!locked); });
    option_->setActiveValue(locked_value);
    lock_->setChecked(true);
}

void LockableOption::setActiveValue(double v) {
    option_->setActiveValue(v);
    lock_->setChecked(v == locked_value_);
}
