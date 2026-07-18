#include "Charts/ChartXY.hpp"
#include <QHBoxLayout>
#include <algorithm>

ChartXY::ChartXY(const QString& title, QWidget* parent) : QWidget(parent) {
    auto* hl = new QHBoxLayout(this);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(4);

    chart_combined_ = make_chart(title);
    chart_x_        = make_chart(title + " X");
    chart_y_        = make_chart(title + " Y");

    series_combined_       = new QLineSeries;
    series_x_on_combined_  = new QLineSeries;
    series_x_              = new QLineSeries;
    series_y_              = new QLineSeries;
    dot_combined_          = new QScatterSeries;
    dot_x_                 = new QScatterSeries;

    series_combined_->setName("Combined");
    series_x_on_combined_->setName("X");
    series_x_->setName("X");
    series_y_->setName("Y");
    dot_combined_->setName("Last");
    dot_x_->setName("Last");

    series_x_on_combined_->setColor(Qt::blue);
    series_x_->setColor(Qt::blue);
    series_y_->setColor(Qt::red);
    dot_combined_->setMarkerSize(8);
    dot_x_->setMarkerSize(8);
    dot_combined_->setColor(Qt::darkGreen);
    dot_x_->setColor(Qt::darkGreen);

    QPen pen; pen.setWidth(2);
    series_combined_->setPen(pen);
    series_x_on_combined_->setPen(pen);
    series_x_->setPen(pen);
    series_y_->setPen(pen);

    chart_combined_->addSeries(series_combined_);
    chart_combined_->addSeries(series_x_on_combined_);
    chart_combined_->addSeries(dot_combined_);
    chart_x_->addSeries(series_x_);
    chart_x_->addSeries(dot_x_);
    chart_y_->addSeries(series_y_);

    chart_combined_->createDefaultAxes();
    chart_x_->createDefaultAxes();
    chart_y_->createDefaultAxes();

    view_combined_ = make_view(chart_combined_);
    view_x_        = make_view(chart_x_);
    view_y_        = make_view(chart_y_);

    hl->addWidget(view_combined_);
    hl->addWidget(view_x_);
    hl->addWidget(view_y_);

    setMode(true);
}

QChart* ChartXY::make_chart(const QString& title) {
    auto* c = new QChart;
    c->setTitle(title);
    c->legend()->setVisible(false);
    c->setMargins(QMargins(4, 4, 4, 4));
    return c;
}

QChartView* ChartXY::make_view(QChart* chart) {
    auto* v = new QChartView(chart);
    v->setRenderHint(QPainter::Antialiasing);
    v->setRubberBand(QChartView::RectangleRubberBand);
    v->setMinimumHeight(200);
    return v;
}

void ChartXY::setMode(bool combined) {
    is_combined_ = combined;
    view_combined_->setVisible(combined);
    view_x_->setVisible(!combined);
    view_y_->setVisible(!combined);
}

void ChartXY::setCombinedData(const QList<QPointF>& pts) {
    series_combined_->replace(pts);
    update_axes(chart_combined_, pts);
}

void ChartXY::setXData(const QList<QPointF>& pts) {
    series_x_on_combined_->replace(pts);
    series_x_->replace(pts);
    update_axes(chart_x_, pts);
}

void ChartXY::setYData(const QList<QPointF>& pts) {
    series_y_->replace(pts);
    update_axes(chart_y_, pts);
}

void ChartXY::setDot(const QPointF& pt) {
    dot_combined_->clear();
    dot_x_->clear();
    dot_combined_->append(pt);
    dot_x_->append(pt);
}

void ChartXY::clearDot() {
    dot_combined_->clear();
    dot_x_->clear();
}

void ChartXY::applyTheme(bool dark) {
    // setTheme() overwrites series colors, pens and legend state — reapply
    // the customizations from the constructor afterwards.
    const QColor x_col   = dark ? QColor(0x55, 0x99, 0xff) : QColor(Qt::blue);
    const QColor y_col   = dark ? QColor(0xff, 0x55, 0x55) : QColor(Qt::red);
    const QColor dot_col = dark ? QColor(0x55, 0xdd, 0x55) : QColor(Qt::darkGreen);

    for (QChart* c : {chart_combined_, chart_x_, chart_y_}) {
        c->setTheme(dark ? QChart::ChartThemeDark : QChart::ChartThemeLight);
        c->legend()->setVisible(false);
        c->setMargins(QMargins(4, 4, 4, 4));
    }

    QPen combined_pen = series_combined_->pen();
    combined_pen.setWidth(2);
    series_combined_->setPen(combined_pen);

    QPen pen; pen.setWidth(2);
    pen.setColor(x_col);
    series_x_on_combined_->setPen(pen);
    series_x_->setPen(pen);
    pen.setColor(y_col);
    series_y_->setPen(pen);

    dot_combined_->setMarkerSize(8);
    dot_x_->setMarkerSize(8);
    dot_combined_->setColor(dot_col);
    dot_x_->setColor(dot_col);
}

void ChartXY::setLogScaleX(bool log_x) {
    if (log_x == log_x_) return;
    log_x_ = log_x;
    for (QChart* c : {chart_combined_, chart_x_, chart_y_})
        swap_x_axis(c, log_x);
}

void ChartXY::swap_x_axis(QChart* chart, bool log_x) {
    auto x_axes = chart->axes(Qt::Horizontal);
    double min_x = 0.1, max_x = 100.0;
    if (!x_axes.isEmpty()) {
        if (auto* v = qobject_cast<QValueAxis*>(x_axes.first())) {
            min_x = v->min(); max_x = v->max();
        } else if (auto* l = qobject_cast<QLogValueAxis*>(x_axes.first())) {
            min_x = l->min(); max_x = l->max();
        }
        chart->removeAxis(x_axes.first());
        x_axes.first()->deleteLater();
    }

    QAbstractAxis* nx;
    if (log_x) {
        auto* l = new QLogValueAxis(chart);
        l->setBase(10.0);
        l->setRange(std::max(min_x, 0.1), std::max(max_x, 1.0));
        nx = l;
    } else {
        auto* v = new QValueAxis(chart);
        v->setRange(min_x, max_x);
        nx = v;
    }
    chart->addAxis(nx, Qt::AlignBottom);
    for (auto* s : chart->series())
        s->attachAxis(nx);
}

void ChartXY::update_axes(QChart* chart, const QList<QPointF>& pts) {
    if (pts.isEmpty()) return;
    double min_x = pts.first().x(), max_x = pts.last().x();
    double min_y = 1e9, max_y = -1e9;
    for (const auto& p : pts) {
        min_y = std::min(min_y, p.y());
        max_y = std::max(max_y, p.y());
    }
    double pad_y = (max_y - min_y) * 0.05;
    if (pad_y == 0) pad_y = 0.1;

    auto x_axes = chart->axes(Qt::Horizontal);
    auto y_axes = chart->axes(Qt::Vertical);
    if (!x_axes.isEmpty()) {
        if (auto* ax = qobject_cast<QValueAxis*>(x_axes.first()))
            ax->setRange(min_x, max_x);
        else if (auto* lx = qobject_cast<QLogValueAxis*>(x_axes.first()))
            lx->setRange(std::max(min_x, 0.1), std::max(max_x, 1.0));
    }
    if (!y_axes.isEmpty())
        if (auto* ay = qobject_cast<QValueAxis*>(y_axes.first()))
            ay->setRange(min_y - pad_y, max_y + pad_y);
}
