#pragma once

#include "Calculator.hpp"
#include "Charts/ChartXY.hpp"

#include <QSplitter>
#include <QTimer>
#include <QWidget>

// The three chart rows: Sensitivity, Velocity and Gain. Equivalent to C# AccelCharts.
class AccelCharts : public QWidget {
    Q_OBJECT
public:
    explicit AccelCharts(QWidget* parent = nullptr);

    // Plots `settings`. `dpi` sets the range of input speeds shown.
    void show(const rawaccel::modifier_settings& settings, double dpi);

    // Which arrangement of lines and graphs a profile needs.
    static ChartMode modeFor(const rawaccel::profile& prof);

    void setShowVelocityAndGain(bool show);

    // Marks a movement, in counts/ms, on every chart.
    void setLastMove(double speed_x, double speed_y);
    void setShowLastMove(bool show);

    void applyTheme(const ColorScheme& scheme);
    void setLogScaleX(bool log_x);

    ChartXY* sensitivity() const { return sensitivity_; }
    ChartXY* velocity() const    { return velocity_; }
    ChartXY* gain() const        { return gain_; }

    // Splitter layout persistence.
    QByteArray splitterState() const { return splitter_->saveState(); }
    void restoreSplitterState(const QByteArray& state) { splitter_->restoreState(state); }

private:
    ChartXY* sensitivity_;
    ChartXY* velocity_;
    ChartXY* gain_;
    QSplitter* splitter_;

    Calculator   calc_;
    AllChartData data_;
    ChartMode    mode_ = ChartMode::Combined;

    // Mice report up to 8000 times a second, so dots are drawn on a timer
    QTimer* draw_timer_;
    bool    show_last_move_ = true;
    double  speed_x_ = 0;
    double  speed_y_ = 0;

    void draw_dots();
};
