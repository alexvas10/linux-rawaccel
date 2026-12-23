#pragma once

#include "Theming/ColorScheme.hpp"

#include <QWidget>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QLogValueAxis>
#include <QtCharts/QScatterSeries>
#include <QtCharts/QValueAxis>

// How the X and Y settings are shown. Equivalent to the C# ChartState classes.
enum class ChartMode {
    Combined,   // one line, for settings that treat every direction alike
    XYOneGraph, // X and Y lines on one graph
    XYTwoGraph, // separate X and Y graphs
};

// One row of charts. Equivalent to C# ChartXY.
class ChartXY : public QWidget {
    Q_OBJECT
public:
    // `fit_y` scales the Y axis to the data; otherwise it starts at zero.
    ChartXY(const QString& title, const QString& y_axis_title, const QString& series_name,
            bool fit_y, QWidget* parent = nullptr);

    void setMode(ChartMode mode);

    // `second` is ignored in Combined mode.
    void setData(const QList<QPointF>& first, const QList<QPointF>& second = {});
    void setDots(const QPointF& first, const QPointF& second = {});
    void clearDots();

    void setLogScaleX(bool log_x);
    void applyTheme(const ColorScheme& scheme);

    QLineSeries*    firstLine() const  { return line_; }
    QLineSeries*    secondLine() const { return mode_ == ChartMode::XYTwoGraph ? right_line_ : line_y_; }
    QScatterSeries* firstDot() const   { return dot_; }
    QScatterSeries* secondDot() const  { return mode_ == ChartMode::XYTwoGraph ? right_dot_ : dot_y_; }

private:
    QString title_;
    bool    fit_y_;
    bool    log_x_ = false;
    ChartMode mode_ = ChartMode::Combined;

    // The left graph holds everything except the separate Y graph
    QChartView* left_view_;
    QChartView* right_view_;
    QChart*     left_;
    QChart*     right_;

    QLineSeries*    line_;
    QLineSeries*    line_y_;
    QScatterSeries* dot_;
    QScatterSeries* dot_y_;
    QLineSeries*    right_line_;
    QScatterSeries* right_dot_;

    QChartView* make_view(const QString& y_axis_title);
    void set_x_axis(QChart* chart);
    void fit_axes(QChart* chart, const QList<const QLineSeries*>& lines);
};
