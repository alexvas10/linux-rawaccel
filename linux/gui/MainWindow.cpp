#include "MainWindow.hpp"

#include "DeviceMenu.hpp"
#include "rawaccel-version.h"

#include <QActionGroup>
#include <QApplication>
#include <QButtonGroup>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QMenuBar>
#include <QMessageBox>
#include <QScrollBar>
#include <QSettings>
#include <QStatusBar>
#include <QStyle>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidgetAction>

static constexpr int WRITE_DELAY_MS = static_cast<int>(rawaccel::WRITE_DELAY);
static constexpr int DEFAULT_CHART_DPI       = 1200;
static constexpr int DEFAULT_CHART_POLL_RATE = 1000;

MainWindow::MainWindow(QWidget* parent, const QString& socket_path) : QMainWindow(parent) {
    setWindowTitle("Raw Accel");
    resize(1200, 700);

    // Remember the system look so the theme menu can restore it
    default_style_   = QApplication::style()->objectName();
    default_palette_ = QApplication::palette();

    auto* central = new QWidget(this);
    setCentralWidget(central);
    auto* hl = new QHBoxLayout(central);
    hl->setContentsMargins(4, 4, 4, 4);
    hl->setSpacing(6);

    scroll_ = new QScrollArea(this);
    scroll_->setWidgetResizable(true);
    scroll_->setFrameShape(QFrame::NoFrame);
    scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_->setWidget(buildSettingsPanel());
    hl->addWidget(scroll_);

    charts_ = new AccelCharts(this);
    hl->addWidget(charts_, 1);

    status_label_ = new QLabel("Connecting...", this);
    statusBar()->addWidget(status_label_);

    setupMenuBar();

    accel_gui_ = new AccelGUI(form_, charts_, this, socket_path);
    connect(accel_gui_, &AccelGUI::statusChanged, this, [this](const QString& text, bool error) {
        status_label_->setText(text);
        status_label_->setStyleSheet(error ? "color: #d04040;" : "");
    });
    connect(accel_gui_, &AccelGUI::lastMoveChanged, last_move_label_, &QLabel::setText);
    connect(accel_gui_, &AccelGUI::badInput, this,
            [this](const QString& message) { QMessageBox::warning(this, "bad input", message); });
    connect(accel_gui_, &AccelGUI::daemonError, this,
            [this](const QString& message) { QMessageBox::warning(this, "Raw Accel", message); });

    write_delay_timer_ = new QTimer(this);
    write_delay_timer_->setSingleShot(true);
    write_delay_timer_->setInterval(WRITE_DELAY_MS);
    connect(write_delay_timer_, &QTimer::timeout, this, [this] {
        apply_btn_->setText("Apply");
        reset_btn_->setText("Reset");
        apply_btn_->setEnabled(true);
        reset_btn_->setEnabled(true);
        device_menu_act_->setEnabled(true);
    });
    connect(apply_btn_, &QPushButton::clicked, this, [this] {
        startWriteDelay(apply_btn_);
        accel_gui_->apply();
    });
    connect(reset_btn_, &QPushButton::clicked, this, [this] {
        startWriteDelay(reset_btn_);
        accel_gui_->reset();
    });

    // Restore persisted window layout
    QSettings settings;
    restoreGeometry(settings.value("window/geometry").toByteArray());
    charts_->restoreSplitterState(settings.value("window/chartSplitter").toByteArray());
    updateComponentLayout();

    // Initialize after event loop starts
    QMetaObject::invokeMethod(this, [this] { accel_gui_->initialize(auto_apply_act_->isChecked()); },
                              Qt::QueuedConnection);
}

void MainWindow::closeEvent(QCloseEvent* event) {
    QSettings settings;
    settings.setValue("window/geometry", saveGeometry());
    settings.setValue("window/chartSplitter", charts_->splitterState());
    settings.setValue("charts/dpi", form_.chart_dpi->value());
    settings.setValue("charts/pollRate", form_.chart_poll_rate->value());
    settings.setValue("view/showVelocityGain", vel_gain_act_->isChecked());
    settings.setValue("view/showLastMouseMove", last_move_act_->isChecked());
    settings.setValue("view/logScaleX", log_x_act_->isChecked());
    settings.setValue("advanced/applyOnStartup", auto_apply_act_->isChecked());
    QMainWindow::closeEvent(event);
}

// A framed panel that opens and closes when its title is clicked
static QFrame* makeSection(const QString& title, const QList<QWidget*>& contents) {
    auto* frame = new QFrame;
    frame->setObjectName("sectionPanel");
    auto* vl = new QVBoxLayout(frame);
    vl->setContentsMargins(0, 4, 0, 4);
    vl->setSpacing(4);

    auto* button = new QToolButton(frame);
    button->setCheckable(true);
    button->setAutoRaise(true);
    button->setObjectName("sectionTitle");
    vl->addWidget(button);

    auto* body = new QWidget(frame);
    auto* bl = new QVBoxLayout(body);
    bl->setContentsMargins(0, 0, 0, 0);
    bl->setSpacing(4);
    for (auto* w : contents) bl->addWidget(w);
    vl->addWidget(body);

    auto toggle = [button, body, title](bool open) {
        button->setText(title + (open ? " \u25B2" : " \u25BC"));
        body->setVisible(open);
    };
    QObject::connect(button, &QToolButton::toggled, body, toggle);
    toggle(false);
    return frame;
}

QWidget* MainWindow::buildSettingsPanel() {
    auto* panel = new QWidget;
    auto* vl = new QVBoxLayout(panel);
    vl->setContentsMargins(4, 4, 4, 4);
    vl->setSpacing(4);

    // Column headings
    auto* current = makeActiveLabel(panel);
    current->setText("Current");
    lock_label_ = new QLabel("Lock X & Y", panel);
    lock_label_->setFixedWidth(OptionColumns::LOCK);
    lock_label_->setAlignment(Qt::AlignCenter);
    auto* header = new QHBoxLayout;
    header->setSpacing(4);
    header->addSpacing(OptionColumns::LABEL + OptionColumns::FIELD + 8);
    header->addWidget(current);
    header->addWidget(lock_label_);
    header->addStretch();
    vl->addLayout(header);

    form_.sensitivity = new OptionWidget("Sens Multiplier", panel);
    form_.yx_ratio    = new LockableOption("Y to X ratio", 1, panel);
    form_.rotation    = new OptionWidget("Rotation", panel);
    vl->addWidget(form_.sensitivity);
    vl->addWidget(form_.yx_ratio);

    // The X/Y lock shares the rotation row, under the other lock
    form_.xy_lock = new QCheckBox(panel);
    form_.xy_lock->setToolTip("Use the same acceleration settings for X and Y");
    form_.xy_lock->setChecked(true);
    auto* lock_cell = new QWidget(panel);
    lock_cell->setFixedWidth(OptionColumns::LOCK);
    auto* lock_layout = new QHBoxLayout(lock_cell);
    lock_layout->setContentsMargins(0, 0, 0, 0);
    lock_layout->addWidget(form_.xy_lock, 0, Qt::AlignCenter);
    auto* rotation_row = new QHBoxLayout;
    rotation_row->setSpacing(4);
    rotation_row->addWidget(form_.rotation);
    rotation_row->addWidget(lock_cell);
    rotation_row->addStretch();
    vl->addLayout(rotation_row);

    form_.panel_x = new AccelTypePanel(panel);
    form_.panel_y = new AccelTypePanel(panel);
    form_.panel_y->setTitle("Y", true);
    auto* sets = new QHBoxLayout;
    sets->setSpacing(8);
    sets->addWidget(form_.panel_x);
    sets->addWidget(form_.panel_y);
    vl->addLayout(sets);

    // Anisotropy
    form_.whole        = new QCheckBox("Whole");
    form_.by_component = new QCheckBox("By Component");
    form_.whole->setChecked(true);
    auto* combine = new QButtonGroup(panel);
    combine->setExclusive(true);
    combine->addButton(form_.whole);
    combine->addButton(form_.by_component);
    auto* combine_row = new QWidget;
    auto* combine_layout = new QHBoxLayout(combine_row);
    combine_layout->setContentsMargins(OptionColumns::LABEL + 4, 0, 0, 0);
    combine_layout->addWidget(form_.whole);
    combine_layout->addWidget(form_.by_component);
    combine_layout->addStretch();

    auto* aniso_header = new QWidget;
    auto* aniso_layout = new QHBoxLayout(aniso_header);
    aniso_layout->setContentsMargins(OptionColumns::LABEL + 4, 0, 0, 0);
    aniso_layout->setSpacing(4);
    for (const char* axis : {"X", "Y"}) {
        auto* label = new QLabel(axis, aniso_header);
        label->setFixedWidth((OptionColumns::FIELD - 4) / 2);
        label->setAlignment(Qt::AlignCenter);
        aniso_layout->addWidget(label);
    }
    auto* aniso_current = makeActiveLabel(aniso_header);
    aniso_current->setText("Current");
    aniso_layout->addWidget(aniso_current);
    aniso_layout->addStretch();

    form_.domain  = new OptionXYWidget("Domain");
    form_.range   = new OptionXYWidget("Range");
    form_.lp_norm = new OptionWidget("Lp Norm");
    vl->addWidget(makeSection("Anisotropy", {aniso_header, form_.domain, form_.range,
                                             form_.lp_norm, combine_row}));

    // Settings the Windows GUI leaves to settings.json
    form_.snap      = new OptionWidget("Angle Snapping");
    form_.speed_cap = new OptionWidget("Input Speed Cap");
    form_.snap->setToolTip("Degrees, from 0 to 45");
    form_.speed_cap->setToolTip("0 for no cap");
    vl->addWidget(makeSection("More", {form_.snap, form_.speed_cap}));

    apply_btn_ = new QPushButton("Apply", panel);
    apply_btn_->setDefault(true);
    reset_btn_ = new QPushButton("Reset", panel);
    reset_btn_->setToolTip("Turns acceleration off until settings are applied again or the "
                           "daemon restarts. Saved settings are kept.");
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(apply_btn_);
    buttons->addWidget(reset_btn_);
    vl->addSpacing(8);
    vl->addLayout(buttons);

    last_move_label_ = new QLabel("Last (x, y): (x, y)", panel);
    last_move_label_->setAlignment(Qt::AlignCenter);
    vl->addWidget(last_move_label_);
    vl->addStretch(1);

    connect(form_.xy_lock, &QCheckBox::toggled, this, &MainWindow::updateComponentLayout);
    connect(form_.whole, &QCheckBox::toggled, this, &MainWindow::updateComponentLayout);
    return panel;
}

void MainWindow::updateComponentLayout() {
    const bool whole = form_.whole->isChecked();
    const bool two_sets = !whole && !form_.xy_lock->isChecked();

    form_.lp_norm->setAvailable(whole);
    form_.xy_lock->setVisible(!whole);
    form_.panel_y->setVisible(two_sets);
    form_.panel_x->setTitle(whole ? "" : two_sets ? "X" : "X = Y");

    auto* panel = scroll_->widget();
    panel->layout()->activate();
    scroll_->setFixedWidth(panel->minimumSizeHint().width()
                           + scroll_->verticalScrollBar()->sizeHint().width());
}

void MainWindow::setupMenuBar() {
    QSettings settings;

    // Desktops with a global menu would take the menus out of the window, and
    // the DPI and poll rate fields can't be shown there
    menuBar()->setNativeMenuBar(false);

    // ── Charts ──
    auto* charts_menu = menuBar()->addMenu("&Charts");
    auto* scale_menu  = charts_menu->addMenu("Scale by Mouse Settings");
    auto add_field = [&](const QString& name, const QString& key, int fallback) {
        double saved = settings.value(key, fallback).toDouble();
        auto* field = new NumberField(saved >= 1 ? saved : fallback, 1, 1e6);
        auto* row   = new QWidget;
        auto* hl    = new QHBoxLayout(row);
        hl->setContentsMargins(12, 4, 12, 4);
        auto* label = new QLabel(name, row);
        label->setFixedWidth(70);
        field->setFixedWidth(80);
        hl->addWidget(label);
        hl->addWidget(field);
        auto* action = new QWidgetAction(scale_menu);
        action->setDefaultWidget(row);
        scale_menu->addAction(action);
        return field;
    };
    form_.chart_dpi       = add_field("DPI", "charts/dpi", DEFAULT_CHART_DPI);
    form_.chart_poll_rate = add_field("Poll Rate", "charts/pollRate", DEFAULT_CHART_POLL_RATE);
    auto* rescale = scale_menu->addAction("Re-scale by above");
    connect(rescale, &QAction::triggered, this, [this] { accel_gui_->rescaleCharts(); });

    vel_gain_act_ = charts_menu->addAction("Show Velocity && Gain");
    vel_gain_act_->setCheckable(true);
    connect(vel_gain_act_, &QAction::toggled, charts_, &AccelCharts::setShowVelocityAndGain);
    vel_gain_act_->setChecked(settings.value("view/showVelocityGain", false).toBool());

    last_move_act_ = charts_menu->addAction("Show Last Mouse Move");
    last_move_act_->setCheckable(true);
    last_move_act_->setChecked(true);
    connect(last_move_act_, &QAction::toggled, charts_, &AccelCharts::setShowLastMove);
    last_move_act_->setChecked(settings.value("view/showLastMouseMove", true).toBool());

    log_x_act_ = charts_menu->addAction("Log-Scale X Axis");
    log_x_act_->setCheckable(true);
    connect(log_x_act_, &QAction::toggled, charts_, &AccelCharts::setLogScaleX);
    log_x_act_->setChecked(settings.value("view/logScaleX", false).toBool());

    // ── Advanced ──
    auto* advanced_menu = menuBar()->addMenu("&Advanced");
    auto_apply_act_ = advanced_menu->addAction("Apply Settings.json On GUI Startup");
    auto_apply_act_->setCheckable(true);
    auto_apply_act_->setChecked(settings.value("advanced/applyOnStartup", false).toBool());
    device_menu_act_ = advanced_menu->addAction("Device Menu");
    connect(device_menu_act_, &QAction::triggered, this, &MainWindow::openDeviceMenu);

    // ── Themes ──
    auto* themes_menu = menuBar()->addMenu("&Themes");
    auto* theme_group = new QActionGroup(this);
    const auto schemes = ThemeFiles::load();
    auto add_theme = [&](const QString& label, const QString& name) {
        auto* act = themes_menu->addAction(label);
        act->setCheckable(true);
        act->setData(name);
        theme_group->addAction(act);
        return act;
    };
    auto* system_act = add_theme("System", "");
    themes_menu->addSeparator();
    for (const auto& scheme : schemes) add_theme(scheme.name, scheme.name);
    themes_menu->addSeparator();
    connect(themes_menu->addAction("Open Themes Folder"), &QAction::triggered, this,
            [] { QDesktopServices::openUrl(QUrl::fromLocalFile(ThemeFiles::directory())); });

    // Earlier versions stored "system", "light" or "dark"
    QString saved = settings.value("view/theme").toString();
    if (saved == "light") saved = "Light Theme";
    else if (saved == "dark") saved = "Dark Theme";

    system_act->setChecked(true);
    for (auto* act : theme_group->actions())
        if (act->data().toString() == saved) act->setChecked(true);
    applyTheme(theme_group->checkedAction()->data().toString(), schemes);

    connect(theme_group, &QActionGroup::triggered, this, [this](QAction* act) {
        const QString name = act->data().toString();
        applyTheme(name, ThemeFiles::load()); // picks up edits to the files
        QSettings().setValue("view/theme", name);
    });

    // ── Help ──
    auto* help_menu = menuBar()->addMenu("&Help");
    connect(help_menu->addAction("&About"), &QAction::triggered, this, [this] {
        QMessageBox::about(this, "About Raw Accel",
            QString("Raw Accel for Linux\n\nBased on Raw Accel %1\n\n"
                    "An unofficial port of the Windows mouse acceleration driver. "
                    "Settings files work in both.").arg(RA_VER_STRING));
    });
}

void MainWindow::startWriteDelay(QPushButton* clicked) {
    apply_btn_->setEnabled(false);
    reset_btn_->setEnabled(false);
    device_menu_act_->setEnabled(false);
    clicked->setText(QString("Delay : %1 ms").arg(WRITE_DELAY_MS));
    write_delay_timer_->start();
}

void MainWindow::openDeviceMenu() {
    DeviceMenu menu(accel_gui_->userSettings(), accel_gui_->devices(), this);
    connect(accel_gui_, &AccelGUI::devicesChanged, &menu,
            [&] { menu.setDevices(accel_gui_->devices()); });
    if (menu.exec() != QDialog::Accepted) return;

    startWriteDelay(apply_btn_);
    accel_gui_->applyWithDevices(menu.result());
}

void MainWindow::applyTheme(const QString& name, const QList<ColorScheme>& schemes) {
    for (const auto& scheme : schemes) {
        if (scheme.name != name || name.isEmpty()) continue;
        QApplication::setStyle("Fusion");
        QApplication::setPalette(scheme.palette());
        qApp->setStyleSheet(scheme.styleSheet());
        charts_->applyTheme(scheme);
        return;
    }

    // System: the look captured at startup, with matching chart and edit colours
    QApplication::setStyle(default_style_);
    QApplication::setPalette(default_palette_);
    const bool dark = default_palette_.color(QPalette::Window).lightness() < 128;
    const auto scheme = dark ? ColorScheme::dark() : ColorScheme::light();
    qApp->setStyleSheet(QString("QLineEdit[edited=\"true\"] { background: %1; color: %2; }")
                            .arg(scheme.edited_field.name(),
                                 (dark ? scheme.on_edited_field : scheme.on_field).name()));
    charts_->applyTheme(scheme);
}
