#include "Charts/AccelCharts.hpp"

#include <QVBoxLayout>
#include <cmath>

AccelCharts::AccelCharts(QWidget* parent) : QWidget(parent) {
    auto* vl = new QVBoxLayout(this);
    vl->setContentsMargins(0, 0, 0, 0);

    sensitivity_ = new ChartXY("Sensitivity", "Ratio of Output to Input",
                               "Accelerated Sensitivity", true, this);
    velocity_    = new ChartXY("Velocity", "Output Speed (counts/ms)",
                               "Output Velocity", false, this);
    gain_        = new ChartXY("Gain", "Slope of Velocity Chart",
                               "Velocity Gain", true, this);

    splitter_ = new QSplitter(Qt::Vertical, this);
    for (auto* chart : {sensitivity_, velocity_, gain_}) {
        splitter_->addWidget(chart);
        splitter_->setStretchFactor(splitter_->indexOf(chart), 1);
    }
    vl->addWidget(splitter_);

    draw_timer_ = new QTimer(this);
    draw_timer_->setSingleShot(true);
    draw_timer_->setInterval(16);
    connect(draw_timer_, &QTimer::timeout, this, &AccelCharts::draw_dots);

    setShowVelocityAndGain(false);
}

ChartMode AccelCharts::modeFor(const rawaccel::profile& prof) {
    if (!prof.speed_processor_args.whole) return ChartMode::XYTwoGraph;
    const bool directional = prof.yx_output_dpi_ratio != 1
                          || prof.domain_weights.x != prof.domain_weights.y
                          || prof.range_weights.x != prof.range_weights.y;
    return directional ? ChartMode::XYOneGraph : ChartMode::Combined;
}

void AccelCharts::show(const rawaccel::modifier_settings& settings, double dpi) {
    mode_ = modeFor(settings.prof);
    data_ = calc_.calculate(settings, dpi);

    const bool combined = mode_ == ChartMode::Combined;
    const ChartData& first  = combined ? data_.combined : data_.x_axis;
    const ChartData& second = data_.y_axis;

    for (auto* chart : {sensitivity_, velocity_, gain_}) chart->setMode(mode_);
    sensitivity_->setData(first.sensitivity, second.sensitivity);
    velocity_->setData(first.velocity, second.velocity);
    gain_->setData(first.gain, second.gain);
}

void AccelCharts::setShowVelocityAndGain(bool show) {
    velocity_->setVisible(show);
    gain_->setVisible(show);
}

void AccelCharts::setLastMove(double speed_x, double speed_y) {
    speed_x_ = std::abs(speed_x);
    speed_y_ = std::abs(speed_y);
    if (show_last_move_ && !draw_timer_->isActive()) draw_timer_->start();
}

void AccelCharts::setShowLastMove(bool show) {
    show_last_move_ = show;
    if (show) return;
    draw_timer_->stop();
    for (auto* chart : {sensitivity_, velocity_, gain_}) chart->clearDots();
}

void AccelCharts::draw_dots() {
    // Whole mode works on the overall speed, By Component on each axis separately
    const double speed = std::hypot(speed_x_, speed_y_);
    const bool   split = mode_ == ChartMode::XYTwoGraph;
    const double at_x  = split ? speed_x_ : speed;
    const double at_y  = split ? speed_y_ : speed;

    const ChartData& first  = mode_ == ChartMode::Combined ? data_.combined : data_.x_axis;
    const ChartData& second = data_.y_axis;
    auto draw = [&](ChartXY* chart, QList<QPointF> ChartData::* line) {
        chart->setDots(Calculator::pointAt(first.*line, at_x), Calculator::pointAt(second.*line, at_y));
    };
    draw(sensitivity_, &ChartData::sensitivity);
    draw(velocity_, &ChartData::velocity);
    draw(gain_, &ChartData::gain);
}

void AccelCharts::setLogScaleX(bool log_x) {
    for (auto* chart : {sensitivity_, velocity_, gain_}) chart->setLogScaleX(log_x);
}

void AccelCharts::applyTheme(const ColorScheme& scheme) {
    for (auto* chart : {sensitivity_, velocity_, gain_}) chart->applyTheme(scheme);
}
