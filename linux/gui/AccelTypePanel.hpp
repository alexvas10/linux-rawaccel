#pragma once

#include "shared/compat.hpp"
#include "rawaccel-base.hpp"
#include "Layouts/LayoutBase.hpp"
#include "Options/LutEditor.hpp"
#include "Options/OptionWidget.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QWidget>

// Cap type with its input/output caps, plus the slope those caps apply to.
// Equivalent to C# CapOptions.
class CapOptions : public QWidget {
    Q_OBJECT
public:
    explicit CapOptions(const QString& slope_label, QWidget* parent = nullptr);

    void setActiveValues(double slope, const vec2d& cap, rawaccel::cap_mode mode);

    double slope() const { return slope_->value(); }
    vec2d  cap() const   { return {in_->value(), out_->value()}; }
    rawaccel::cap_mode mode() const;

    QComboBox* typeCombo() const { return type_; }

signals:
    void modeChanged();

private:
    OptionWidget* slope_;
    QComboBox*    type_;
    QLabel*       type_active_;
    OptionWidget* in_;
    OptionWidget* out_;

    void apply_layout();
};

// One set of acceleration settings (X or Y).
// Equivalent to C# AccelOptionSet + AccelTypeOptions + per-mode Layouts.
class AccelTypePanel : public QWidget {
    Q_OBJECT
public:
    explicit AccelTypePanel(QWidget* parent = nullptr);

    // Heading above the set; empty for none. `show_current` also labels the
    // column of current values, for a set that isn't under the main heading.
    void setTitle(const QString& title, bool show_current = false);

    // Reads the fields the selected mode uses; the rest keep their defaults.
    // Throws std::runtime_error if the look up table text is invalid.
    void fillArgs(rawaccel::accel_args& args) const;

    // Shows `args` as the current values and resets every field to them.
    void setActiveValues(const rawaccel::accel_args& args);

    QComboBox* modeCombo() const { return mode_combo_; }
    LutEditor* lutEditor() const { return lut_editor_; }

private:
    QWidget*   header_;
    QLabel*    title_;
    QLabel*    current_;
    QComboBox* mode_combo_;
    QLabel*    mode_active_;

    QWidget*   gain_row_;
    QCheckBox* gain_switch_;
    QLabel*    gain_active_;

    CapOptions*   cap_classic_;
    CapOptions*   cap_power_;
    OptionWidget* decay_rate_;
    OptionWidget* gamma_;
    OptionWidget* smooth_;
    OptionWidget* in_jump_;
    OptionWidget* input_offset_;
    OptionWidget* limit_;
    OptionWidget* motivity_;
    OptionWidget* exponent_classic_;
    OptionWidget* exponent_power_;
    OptionWidget* out_jump_;
    OptionWidget* output_offset_;
    OptionWidget* sync_speed_;

    QWidget*   lut_section_;
    LutEditor* lut_editor_;
    QComboBox* lut_apply_;
    QLabel*    lut_apply_active_;

    const ModeLayout* layout_ = &Layouts::Off;

    void apply_layout();
    void update_output_offset();
};
