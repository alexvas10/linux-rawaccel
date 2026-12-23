#pragma once

#include "Options/NumberField.hpp"

#include <QCheckBox>
#include <QLabel>
#include <QWidget>

// Column widths shared by every row, so labels, fields and current values line up.
namespace OptionColumns {
inline constexpr int LABEL  = 110;
inline constexpr int FIELD  = 110;
inline constexpr int ACTIVE = 90;
inline constexpr int LOCK   = 70;
}

// Creates a label for the "Current" column.
QLabel* makeActiveLabel(QWidget* parent);
QString formatActive(double v);

// Name, number field and the value currently in effect. Equivalent to C# Option.
class OptionWidget : public QWidget {
    Q_OBJECT
public:
    explicit OptionWidget(const QString& label, QWidget* parent = nullptr);

    double value() const { return field_->value(); }

    // Shows `v` as the current value and resets the field to it.
    void setActiveValue(double v);

    void setAvailable(bool available) { field_->setAvailable(available); }

    NumberField* field() const { return field_; }

private:
    NumberField* field_;
    QLabel*      active_label_;
};

// Two fields side by side, for values with separate X and Y. Equivalent to C# OptionXY.
class OptionXYWidget : public QWidget {
    Q_OBJECT
public:
    explicit OptionXYWidget(const QString& label, QWidget* parent = nullptr);

    double x() const { return x_->value(); }
    double y() const { return y_->value(); }
    void setActiveValues(double x, double y);

    NumberField* xField() const { return x_; }
    NumberField* yField() const { return y_; }

private:
    NumberField* x_;
    NumberField* y_;
    QLabel*      active_label_;
};

// Option with a lock that holds it at a fixed value. Equivalent to C# LockableOption.
class LockableOption : public QWidget {
    Q_OBJECT
public:
    LockableOption(const QString& label, double locked_value, QWidget* parent = nullptr);

    double value() const { return lock_->isChecked() ? locked_value_ : option_->value(); }
    void setActiveValue(double v);

    QCheckBox*   lock() const { return lock_; }
    NumberField* field() const { return option_->field(); }

private:
    OptionWidget* option_;
    QCheckBox*    lock_;
    double        locked_value_;
};
