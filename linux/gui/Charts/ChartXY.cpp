#include "Charts/ChartXY.hpp"

#include <QGraphicsLayout>
#include <QHBoxLayout>
#include <algorithm>

static constexpr double VERTICAL_MARGIN = 0.1;
static constexpr double LOG_MIN = 0.1;

static QFont small_font() {
    QFont font;
    font.setPointSize(8);
    return font;
}

static void set_fonts(QAbstractAxis* axis) {
    axis->setTitleFont(small_font());
    axis->setLabelsFont(small_font());
}

template <typename Series>
static Series* add_series(QChart* chart, const QString& name) {
    auto* series = new Series;
    series->setName(name);
    chart->addSeries(series);
    return series;
}

ChartXY::ChartXY(const QString& title, const QString& y_axis_title, const QString& series_name,
                 bool fit_y, QWidget* parent)
    : QWidget(parent), title_(title), fit_y_(fit_y)
{
    left_view_  = make_view(y_axis_title);
    right_view_ = make_view(y_axis_title);
    left_  = left_view_->chart();
    right_ = right_view_->chart();

    line_       = add_series<QLineSeries>(left_, series_name);
    line_y_     = add_series<QLineSeries>(left_, "Y: " + series_name);
    dot_        = add_series<QScatterSeries>(left_, "Last Mouse Move");
    dot_y_      = add_series<QScatterSeries>(left_, "Y: Last Mouse Move");
    right_line_ = add_series<QLineSeries>(right_, series_name);
    right_dot_  = add_series<QScatterSeries>(right_, "Last Mouse Move");

    for (QChart* chart : {left_, right_}) {
        for (auto* series : chart->series()) series->attachAxis(chart->axes(Qt::Vertical).first());
        set_x_axis(chart);
    }

    auto* hl = new QHBoxLayout(this);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(4);
    hl->addWidget(left_view_, 1);
    hl->addWidget(right_view_, 1);

    applyTheme(ColorScheme::light());
    setMode(ChartMode::Combined);
}

QChartView* ChartXY::make_view(const QString& y_axis_title) {
    auto* chart = new QChart;
    // Three rows have to fit in one window, so space is tight
    chart->setMargins(QMargins(2, 2, 2, 2));
    chart->layout()->setContentsMargins(0, 0, 0, 0);
    QFont title_font = chart->titleFont();
    title_font.setBold(true);
    title_font.setItalic(true);
    chart->setTitleFont(title_font);
    chart->legend()->setAlignment(Qt::AlignTop);
    chart->legend()->setContentsMargins(0, 0, 0, 0);
    chart->legend()->setFont(small_font());

    auto* y_axis = new QValueAxis;
    y_axis->setTitleText(y_axis_title);
    y_axis->setLabelFormat("%.2f");
    set_fonts(y_axis);
    chart->addAxis(y_axis, Qt::AlignLeft);

    auto* view = new QChartView(chart, this);
    view->setRenderHint(QPainter::Antialiasing);
    view->setRubberBand(QChartView::RectangleRubberBand);
    view->setMinimumHeight(200);
    return view;
}

void ChartXY::setMode(ChartMode mode) {
    mode_ = mode;
    const bool two = mode == ChartMode::XYTwoGraph;
    right_view_->setVisible(two);
    left_->setTitle(two ? title_ + " : X" : title_);
    right_->setTitle(title_ + " : Y");

    const bool one_graph = mode == ChartMode::XYOneGraph;
    line_y_->setVisible(one_graph);
    dot_y_->setVisible(one_graph);
    clearDots();
}

void ChartXY::setData(const QList<QPointF>& first, const QList<QPointF>& second) {
    line_->replace(first);
    line_y_->replace(mode_ == ChartMode::XYOneGraph ? second : QList<QPointF>{});
    right_line_->replace(mode_ == ChartMode::XYTwoGraph ? second : QList<QPointF>{});
    fit_axes(left_, {line_, line_y_});
    fit_axes(right_, {right_line_});
}

void ChartXY::setDots(const QPointF& first, const QPointF& second) {
    dot_->replace(QList<QPointF>{first});
    if (mode_ != ChartMode::Combined) secondDot()->replace(QList<QPointF>{second});
}

void ChartXY::clearDots() {
    for (auto* dot : {dot_, dot_y_, right_dot_}) dot->clear();
}

void ChartXY::applyTheme(const ColorScheme& scheme) {
    const QColor& fg = scheme.chart_foreground;
    QColor grid = fg;
    grid.setAlpha(60);

    for (QChart* chart : {left_, right_}) {
        chart->setBackgroundBrush(scheme.chart_background);
        chart->setTitleBrush(fg);
        chart->legend()->setLabelColor(fg);
        for (auto* axis : chart->axes()) {
            axis->setLabelsColor(fg);
            axis->setTitleBrush(fg);
            axis->setLinePenColor(fg);
            axis->setGridLineColor(grid);
        }
    }

    for (auto* line : {line_, right_line_}) line->setPen(QPen(scheme.primary, 3));
    line_y_->setPen(QPen(scheme.secondary, 3));
    for (auto* dot : {dot_, dot_y_, right_dot_}) {
        dot->setMarkerSize(9);
        dot->setColor(scheme.mouse_movement);
        dot->setBorderColor(scheme.mouse_movement);
    }
}

void ChartXY::setLogScaleX(bool log_x) {
    if (log_x == log_x_) return;
    log_x_ = log_x;
    set_x_axis(left_);
    set_x_axis(right_);
    fit_axes(left_, {line_, line_y_});
    fit_axes(right_, {right_line_});
}

void ChartXY::set_x_axis(QChart* chart) {
    QAbstractAxis* axis;
    if (log_x_) {
        auto* log_axis = new QLogValueAxis;
        log_axis->setBase(10);
        axis = log_axis;
    } else {
        auto* value_axis = new QValueAxis;
        value_axis->setTickCount(7);
        axis = value_axis;
    }
    set_fonts(axis);
    axis->setTitleText("Input Speed (counts/ms)");

    const auto old_axes = chart->axes(Qt::Horizontal);
    if (!old_axes.isEmpty()) {
        auto* old = old_axes.first();
        axis->setLabelsColor(old->labelsColor());
        axis->setTitleBrush(old->titleBrush());
        axis->setLinePenColor(old->linePenColor());
        axis->setGridLineColor(old->gridLineColor());
        chart->removeAxis(old);
        delete old;
    }
    chart->addAxis(axis, Qt::AlignBottom);
    for (auto* series : chart->series()) series->attachAxis(axis);
}

void ChartXY::fit_axes(QChart* chart, const QList<const QLineSeries*>& lines) {
    double max_x = 0, min_y = 0, max_y = 0;
    bool any = false;
    for (const auto* line : lines) {
        for (const auto& p : line->points()) {
            max_x = std::max(max_x, p.x());
            min_y = any ? std::min(min_y, p.y()) : p.y();
            max_y = any ? std::max(max_y, p.y()) : p.y();
            any = true;
        }
    }
    if (!any) return;

    chart->zoomReset();
    chart->axes(Qt::Horizontal).first()->setRange(log_x_ ? LOG_MIN : 0, max_x);

    // The margin has to widen the range even if the values are negative
    double low  = fit_y_ ? min_y - std::abs(min_y) * VERTICAL_MARGIN : std::min(0.0, min_y);
    double high = max_y + std::abs(max_y) * VERTICAL_MARGIN;
    if (high <= low) high = low + 1;
    chart->axes(Qt::Vertical).first()->setRange(low, high);
}
