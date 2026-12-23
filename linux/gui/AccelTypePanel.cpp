#include "AccelTypePanel.hpp"

#include <QHBoxLayout>
#include <QVBoxLayout>

using rawaccel::cap_mode;

const ModeLayout* Layouts::forArgs(const rawaccel::accel_args& a) {
    if (a.mode == rawaccel::accel_mode::classic)
        return a.exponent_classic == LINEAR_EXPONENT ? &Linear : &Classic;
    for (const auto* layout : ALL)
        if (layout->mode == a.mode) return layout;
    return &Off;
}

static QVBoxLayout* makeColumn(QWidget* parent) {
    auto* vl = new QVBoxLayout(parent);
    vl->setContentsMargins(0, 0, 0, 0);
    vl->setSpacing(4);
    return vl;
}

// A row with a label, a control and a "Current" value
static QWidget* makeRow(const QString& name, QWidget* control, QLabel* active) {
    auto* row = new QWidget;
    auto* hl  = new QHBoxLayout(row);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(4);

    auto* label = new QLabel(name, row);
    label->setFixedWidth(OptionColumns::LABEL);
    label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    control->setFixedWidth(OptionColumns::FIELD);

    hl->addWidget(label);
    hl->addWidget(control);
    hl->addWidget(active);
    hl->addStretch();
    return row;
}

// ─── CapOptions ──────────────────────────────────────────────────────────────

// Dropdown order
static const cap_mode CAP_MODES[] = {cap_mode::in, cap_mode::out, cap_mode::io};

CapOptions::CapOptions(const QString& slope_label, QWidget* parent) : QWidget(parent) {
    slope_ = new OptionWidget(slope_label, this);
    in_    = new OptionWidget("Cap: Input", this);
    out_   = new OptionWidget("Cap: Output", this);

    type_ = new QComboBox;
    type_->addItems({"Input", "Output", "Both"});
    type_active_ = makeActiveLabel(this);

    auto* vl = makeColumn(this);
    vl->addWidget(slope_);
    vl->addWidget(makeRow("Cap Type", type_, type_active_));
    vl->addWidget(in_);
    vl->addWidget(out_);

    connect(type_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] {
        apply_layout();
        emit modeChanged();
    });
    apply_layout();
}

cap_mode CapOptions::mode() const { return CAP_MODES[type_->currentIndex()]; }

void CapOptions::apply_layout() {
    // With both caps given, the slope follows from them
    slope_->setVisible(mode() != cap_mode::io);
    in_->setVisible(mode() != cap_mode::out);
    out_->setVisible(mode() != cap_mode::in);
}

void CapOptions::setActiveValues(double slope, const vec2d& cap, cap_mode mode) {
    slope_->setActiveValue(slope);
    in_->setActiveValue(cap.x);
    out_->setActiveValue(cap.y);
    for (int i = 0; i < 3; ++i)
        if (CAP_MODES[i] == mode) type_->setCurrentIndex(i);
    type_active_->setText(type_->currentText());
}

// ─── AccelTypePanel ──────────────────────────────────────────────────────────

AccelTypePanel::AccelTypePanel(QWidget* parent) : QWidget(parent) {
    auto* vl = makeColumn(this);

    header_ = new QWidget(this);
    title_  = new QLabel(header_);
    title_->setAlignment(Qt::AlignCenter);
    title_->setFixedWidth(OptionColumns::FIELD);
    current_ = makeActiveLabel(header_);
    auto* header = new QHBoxLayout(header_);
    header->setContentsMargins(0, 0, 0, 0);
    header->setSpacing(4);
    header->addSpacing(OptionColumns::LABEL + 4);
    header->addWidget(title_);
    header->addWidget(current_);
    header->addStretch();
    vl->addWidget(header_);

    mode_combo_ = new QComboBox;
    for (const auto* layout : Layouts::ALL) mode_combo_->addItem(layout->display_name);
    mode_combo_->setCurrentText(Layouts::Off.display_name);
    mode_active_ = makeActiveLabel(this);
    vl->addWidget(makeRow("Accel Type", mode_combo_, mode_active_));

    gain_switch_ = new QCheckBox("Gain");
    gain_switch_->setChecked(true);
    gain_active_ = makeActiveLabel(this);
    gain_row_    = makeRow("", gain_switch_, gain_active_);

    cap_classic_      = new CapOptions("Acceleration", this);
    cap_power_        = new CapOptions("Scale", this);
    decay_rate_       = new OptionWidget("Decay Rate", this);
    gamma_            = new OptionWidget("Gamma", this);
    smooth_           = new OptionWidget("Smooth", this);
    in_jump_          = new OptionWidget("Input", this);
    input_offset_     = new OptionWidget("Input Offset", this);
    limit_            = new OptionWidget("Limit", this);
    motivity_         = new OptionWidget("Motivity", this);
    exponent_classic_ = new OptionWidget("Power", this);
    exponent_power_   = new OptionWidget("Exponent", this);
    out_jump_         = new OptionWidget("Output", this);
    output_offset_    = new OptionWidget("Output Offset", this);
    sync_speed_       = new OptionWidget("SyncSpeed", this);

    lut_section_ = new QWidget(this);
    auto* lut_layout = makeColumn(lut_section_);
    auto* lut_hint = new QLabel("This mode is for experts only.\nFormat: x1,y1;x2,y2;...xn,yn;", lut_section_);
    lut_hint->setAlignment(Qt::AlignCenter);
    lut_editor_ = new LutEditor(lut_section_);
    lut_apply_  = new QComboBox;
    lut_apply_->addItems({"Sensitivity", "Velocity"});
    lut_apply_active_ = makeActiveLabel(lut_section_);
    lut_layout->addWidget(lut_hint);
    lut_layout->addWidget(lut_editor_);
    lut_layout->addWidget(makeRow("Apply as", lut_apply_, lut_apply_active_));

    for (QWidget* w : std::initializer_list<QWidget*>{
             gain_row_, cap_classic_, cap_power_, decay_rate_, gamma_, smooth_, in_jump_,
             input_offset_, limit_, motivity_, exponent_classic_, exponent_power_, out_jump_,
             output_offset_, sync_speed_, lut_section_})
        vl->addWidget(w);
    vl->addStretch();

    connect(mode_combo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        layout_ = Layouts::ALL[index];
        apply_layout();
    });
    connect(gain_switch_, &QCheckBox::toggled, this, &AccelTypePanel::update_output_offset);
    connect(cap_power_, &CapOptions::modeChanged, this, &AccelTypePanel::update_output_offset);

    setTitle({});
    setActiveValues(rawaccel::accel_args{});
}

void AccelTypePanel::setTitle(const QString& title, bool show_current) {
    title_->setText(title);
    current_->setText(show_current ? "Current" : "");
    header_->setVisible(!title.isEmpty() || show_current);
}

void AccelTypePanel::apply_layout() {
    gain_row_->setVisible(layout_->show_gain_switch);
    cap_classic_->setVisible(layout_->show_cap_classic);
    cap_power_->setVisible(layout_->show_cap_power);
    decay_rate_->setVisible(layout_->show_decay_rate);
    gamma_->setVisible(layout_->show_gamma);
    smooth_->setVisible(layout_->show_smooth);
    in_jump_->setVisible(layout_->show_jump);
    input_offset_->setVisible(layout_->show_input_offset);
    limit_->setVisible(layout_->show_limit);
    motivity_->setVisible(layout_->show_motivity);
    exponent_classic_->setVisible(layout_->show_power_classic);
    exponent_power_->setVisible(layout_->show_exponent_power);
    out_jump_->setVisible(layout_->show_jump);
    output_offset_->setVisible(layout_->show_output_offset);
    sync_speed_->setVisible(layout_->show_sync_speed);
    lut_section_->setVisible(layout_->show_lut);
}

void AccelTypePanel::update_output_offset() {
    // Power ignores the offset when both caps are given and gain is off
    output_offset_->setAvailable(gain_switch_->isChecked() || cap_power_->mode() != cap_mode::io);
}

void AccelTypePanel::fillArgs(rawaccel::accel_args& out) const {
    rawaccel::accel_args a{};
    const ModeLayout& l = *layout_;

    a.mode = l.mode;
    a.gain = l.show_lut ? lut_apply_->currentText() == "Velocity" : gain_switch_->isChecked();

    if (l.show_decay_rate)     a.decay_rate       = decay_rate_->value();
    if (l.show_gamma)          a.gamma            = gamma_->value();
    if (l.show_smooth)         a.smooth           = smooth_->value();
    if (l.show_input_offset)   a.input_offset     = input_offset_->value();
    if (l.show_limit)          a.limit            = limit_->value();
    if (l.show_motivity)       a.motivity         = motivity_->value();
    if (l.show_exponent_power) a.exponent_power   = exponent_power_->value();
    if (l.show_output_offset)  a.output_offset    = output_offset_->value();
    if (l.show_sync_speed)     a.sync_speed       = sync_speed_->value();
    if (l.show_power_classic)  a.exponent_classic = exponent_classic_->value();
    if (&l == &Layouts::Linear) a.exponent_classic = Layouts::LINEAR_EXPONENT;

    if (l.show_cap_classic) {
        a.acceleration = cap_classic_->slope();
        a.cap          = cap_classic_->cap();
        a.cap_mode     = cap_classic_->mode();
    }
    if (l.show_cap_power) {
        a.scale    = cap_power_->slope();
        a.cap      = cap_power_->cap();
        a.cap_mode = cap_power_->mode();
    }
    if (l.show_jump) a.cap = {in_jump_->value(), out_jump_->value()};

    if (l.show_lut) {
        for (const auto& [x, y] : lut_editor_->points()) {
            a.data[a.length++] = x;
            a.data[a.length++] = y;
        }
    }
    out = a;
}

void AccelTypePanel::setActiveValues(const rawaccel::accel_args& a) {
    layout_ = Layouts::forArgs(a);
    mode_combo_->setCurrentText(layout_->display_name);
    mode_active_->setText(layout_ == &Layouts::LUT ? "LUT" : layout_->display_name);
    apply_layout();

    gain_switch_->setChecked(a.gain);
    gain_active_->setText(a.gain ? "Gain" : "Legacy");
    lut_apply_->setCurrentText(a.gain ? "Velocity" : "Sensitivity");
    lut_apply_active_->setText(lut_apply_->currentText());

    cap_classic_->setActiveValues(a.acceleration, a.cap, a.cap_mode);
    cap_power_->setActiveValues(a.scale, a.cap, a.cap_mode);
    in_jump_->setActiveValue(a.cap.x);
    out_jump_->setActiveValue(a.cap.y);

    decay_rate_->setActiveValue(a.decay_rate);
    gamma_->setActiveValue(a.gamma);
    smooth_->setActiveValue(a.smooth);
    input_offset_->setActiveValue(a.input_offset);
    limit_->setActiveValue(a.limit);
    motivity_->setActiveValue(a.motivity);
    exponent_classic_->setActiveValue(a.exponent_classic);
    exponent_power_->setActiveValue(a.exponent_power);
    output_offset_->setActiveValue(a.output_offset);
    sync_speed_->setActiveValue(a.sync_speed);

    if (a.mode == rawaccel::accel_mode::lookup && a.length > 1)
        lut_editor_->setActivePoints(a.data, a.length);
    else
        lut_editor_->clearActivePoints();
}
