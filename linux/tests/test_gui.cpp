// Drives the real main window against the daemon's IPC server, with no mice attached.
#include "DeviceMenu.hpp"
#include "DeviceResolver.hpp"
#include "IpcServer.hpp"
#include "MainWindow.hpp"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QMenuBar>
#include <QSettings>
#include <QTemporaryDir>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <mutex>

using namespace rawaccel_linux;
using nlohmann::json;
using rawaccel::accel_mode;
using rawaccel::cap_mode;

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

static const char* ACCEL_X  = "Whole or horizontal accel parameters";
static const char* ACCEL_Y  = "Vertical accel parameters";
static const char* DPI_KEY  = "DPI (normalizes input speed unit: counts/ms -> in/s)";
static const char* RATE_KEY = "Polling rate Hz (keep at 0 for automatic adjustment)";
static const char* HALFLIFE = "Time in ms after which an input is weighted at half its original value.";
static const char* SPEED    = "Input speed calculation parameters";

// Stands in for the daemon
struct FakeDaemon {
    std::mutex mutex;
    LoadedSettings active, saved;
    json devices = json::array({{{"name", "Mouse A"}, {"id", "HID\\VID_046D&PID_C08B"}},
                                {{"name", "Mouse B"}, {"id", "HID\\VID_1532&PID_0084"}}});
    std::unique_ptr<IpcServer> server;

    FakeDaemon(const std::string& socket, const json& initial) {
        active = saved = settings_from_json(initial.dump());
        IpcHandlers h;
        h.write   = [this](const LoadedSettings& s) { std::lock_guard l(mutex); active = saved = s; };
        h.reset   = [this] { std::lock_guard l(mutex); active = settings_from_json("{}"); };
        h.active  = [this] { std::lock_guard l(mutex); return active; };
        h.saved   = [this] { std::lock_guard l(mutex); return saved; };
        h.devices = [this] { std::lock_guard l(mutex); return devices; };
        server = std::make_unique<IpcServer>(h, socket);
    }
    json activeJson() { std::lock_guard l(mutex); return json::parse(settings_to_json(active)); }
    json savedJson()  { std::lock_guard l(mutex); return json::parse(settings_to_json(saved)); }
    rawaccel::profile profile() { std::lock_guard l(mutex); return active.profiles[0].prof; }
};

template <typename F>
static bool waitFor(F done) {
    QElapsedTimer t;
    t.start();
    while (!done()) {
        if (t.elapsed() > 3000) return false;
        QApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return true;
}

static json initial_settings() {
    return {
        {"defaultDeviceConfig", {{"disable", false}, {DPI_KEY, 0}, {RATE_KEY, 0}}},
        {"profiles", {
            {{"name", "default"}, {"Output DPI", 500.0}, {"Degrees of angle snapping", 3.0},
             {"L/R output DPI ratio (left sens multiplier)", 1.5},
             {SPEED, {{"lpNorm", 2.0}, {HALFLIFE, 4.0}}},
             {ACCEL_X, {{"mode", "natural"}, {"limit", 0.8}, {"decayRate", 0.000123456789}}},
             {ACCEL_Y, {{"mode", "jump"}}}},
            {{"name", "second"}, {"Output DPI", 700.0}},
        }},
        {"devices", {
            {{"name", "Mouse A"}, {"profile", "second"}, {"id", "HID\\VID_046D&PID_C08B&MI_00"},
             {"config", {{"disable", false}, {DPI_KEY, 1600}, {RATE_KEY, 0}, {"minimumTime", 0.2}}}},
            {{"name", "Unplugged"}, {"profile", "default"}, {"id", "HID\\VID_AAAA&PID_BBBB"},
             {"config", {{"disable", true}, {DPI_KEY, 0}, {RATE_KEY, 0}}}},
        }},
    };
}

static void test_number_field() {
    NumberField f;
    f.setDefault(0.000123456789012);
    CHECK(f.text() == "0.000123457");
    CHECK(f.value() == 0.000123456789012); // not rounded to what is shown
    CHECK(!f.property("edited").toBool());

    f.setText("2.5");
    CHECK(near(f.value(), 2.5)); // counts even while still typing
    emit f.editingFinished();
    CHECK(f.property("edited").toBool());

    f.setText("nonsense");
    CHECK(near(f.value(), 2.5));
    emit f.editingFinished();
    CHECK(f.text() == "2.5");
    for (const char* bad : {"nan", "inf", ""}) {
        f.setText(bad);
        CHECK(near(f.value(), 2.5));
    }

    f.setDefault(7);
    f.setAvailable(false);
    CHECK(f.text().isEmpty() && near(f.value(), 7));
    f.setAvailable(true);
    CHECK(f.text() == "7");
}

static QString lut_error(const char* text) {
    try { LutEditor::parse(text); } catch (const std::exception& e) { return e.what(); }
    return {};
}

static void test_lut_text() {
    auto points = LutEditor::parse(" 1,2; 3.5,4;\n5,6; ");
    CHECK(points.size() == 3 && points[1].first == 3.5f && points[1].second == 4.f);
    CHECK(lut_error("").startsWith("Text must be entered"));
    CHECK(lut_error("1,1").startsWith("At least 2"));
    CHECK(lut_error("1,1;2").contains("index 1 is malformed"));
    CHECK(lut_error("0,0;1,1").contains("implied"));
    CHECK(lut_error("2,1;2,2").contains("previous x-value"));
    CHECK(lut_error("1,1;2,0").startsWith("Y-value"));
    CHECK(lut_error("1,1;x,2").startsWith("X-value"));
    CHECK(lut_error("1,1;nan,2").startsWith("X-value"));
    QString many;
    for (int i = 1; i <= 258; ++i) many += QString("%1,1;").arg(i);
    CHECK(lut_error(qPrintable(many)).startsWith("Number of points"));

    // Shown points read back as the same numbers
    LutEditor editor;
    const float data[] = {0.1f, 1.23456789f, 1e-3f, 3.3333333f};
    editor.setActivePoints(data, 4);
    CHECK(editor.entry()->toPlainText().contains("1.2345679"));
}

// Every mode has to be accepted by the daemon and come back as the same mode
static void test_modes(MainWindow& win, FakeDaemon& daemon, QStringList& errors) {
    auto& form = win.form();
    for (const auto* layout : Layouts::ALL) {
        errors.clear();
        form.panel_x->modeCombo()->setCurrentText(layout->display_name);
        if (layout == &Layouts::LUT) form.panel_x->lutEditor()->entry()->setPlainText("1,1;10,2;");
        win.accelGui()->apply();
        if (!errors.isEmpty()) printf("%s: %s\n", qPrintable(layout->display_name), qPrintable(errors[0]));
        CHECK(errors.isEmpty());

        auto args = daemon.profile().accel_x;
        CHECK(args.mode == layout->mode);
        if (layout == &Layouts::Linear) CHECK(args.exponent_classic == 2);
        CHECK(form.panel_x->modeCombo()->currentText()
              == (layout == &Layouts::Classic ? "Linear" : layout->display_name)); // exponent is 2

        bool finite = true;
        for (const auto& p : win.charts()->sensitivity()->firstLine()->points())
            finite = finite && std::isfinite(p.y());
        CHECK(finite);
        CHECK(win.charts()->sensitivity()->firstLine()->count() > 100);
    }
}

static void test_apply(MainWindow& win, FakeDaemon& daemon, QStringList& errors) {
    auto& form = win.form();

    // Loading shows what is in effect, without altering it
    CHECK(near(form.sensitivity->value(), 0.5));
    CHECK(form.panel_x->modeCombo()->currentText() == "Natural");
    CHECK(!form.xy_lock->isChecked()); // X and Y differ
    CHECK(form.whole->isChecked());

    const json before = daemon.savedJson();
    win.accelGui()->apply();
    CHECK(errors.isEmpty());
    json after = daemon.savedJson();
    CHECK(after["profiles"][0][ACCEL_X]["limit"] == 0.8);
    CHECK(after["profiles"][0][ACCEL_X]["decayRate"] == 0.000123456789);
    CHECK(after == before);

    // Charts only follow applied settings
    auto top = [&] { return win.charts()->sensitivity()->firstLine()->points().last().y(); };
    const double old_top = top();
    form.sensitivity->field()->setEntered(2);
    QApplication::processEvents();
    CHECK(near(top(), old_top));
    win.accelGui()->apply();
    CHECK(near(top(), old_top * 4));
    CHECK(near(daemon.profile().output_dpi, 2000));

    // Bad input is reported and nothing changes
    form.panel_x->modeCombo()->setCurrentText("LookUpTable");
    form.panel_x->lutEditor()->entry()->setPlainText("0,0;1,1");
    win.accelGui()->apply();
    CHECK(errors.size() == 1 && errors[0].contains("implied"));
    form.panel_x->modeCombo()->setCurrentText("Natural");
    form.sensitivity->field()->setEntered(0);
    win.accelGui()->apply();
    CHECK(errors.size() == 2);
    CHECK(near(daemon.profile().output_dpi, 2000));
    form.sensitivity->field()->setEntered(2);
    errors.clear();
}

static void test_whole_and_component(MainWindow& win, FakeDaemon& daemon) {
    auto& form = win.form();
    CHECK(form.lp_norm->field()->isEnabled());
    CHECK(form.panel_y->isHidden() && form.xy_lock->isHidden());

    form.lp_norm->field()->setEntered(3);
    form.by_component->setChecked(true);
    CHECK(!form.whole->isChecked());
    CHECK(!form.lp_norm->field()->isEnabled());
    CHECK(form.domain->xField()->isEnabled() && form.range->yField()->isEnabled());
    CHECK(!form.xy_lock->isHidden());

    form.xy_lock->setChecked(false);
    CHECK(!form.panel_y->isHidden());
    form.panel_x->modeCombo()->setCurrentText("Power");
    form.panel_y->modeCombo()->setCurrentText("Off");
    win.accelGui()->apply();
    auto prof = daemon.profile();
    CHECK(!prof.speed_processor_args.whole && near(prof.speed_processor_args.lp_norm, 2));
    CHECK(prof.accel_x.mode == accel_mode::power && prof.accel_y.mode == accel_mode::noaccel);
    CHECK(AccelCharts::modeFor(prof) == ChartMode::XYTwoGraph);
    CHECK(!form.xy_lock->isChecked());

    form.xy_lock->setChecked(true);
    CHECK(form.panel_y->isHidden());
    win.accelGui()->apply();
    CHECK(daemon.profile().accel_y.mode == accel_mode::power);
    CHECK(form.xy_lock->isChecked());

    // Whole, with a Y ratio: both lines on one graph
    form.whole->setChecked(true);
    form.yx_ratio->lock()->setChecked(false);
    form.yx_ratio->field()->setEntered(1.5);
    win.accelGui()->apply();
    CHECK(AccelCharts::modeFor(daemon.profile()) == ChartMode::XYOneGraph);
    auto* chart = win.charts()->sensitivity();
    CHECK(near(chart->secondLine()->points().last().y(), chart->firstLine()->points().last().y() * 1.5));

    // Locking the ratio sets it back to 1
    CHECK(!form.yx_ratio->lock()->isChecked());
    form.yx_ratio->lock()->setChecked(true);
    win.accelGui()->apply();
    CHECK(near(daemon.profile().yx_output_dpi_ratio, 1));
    CHECK(AccelCharts::modeFor(daemon.profile()) == ChartMode::Combined);
}

static void test_dots(MainWindow& win, FakeDaemon& daemon) {
    QString label;
    QObject::connect(win.accelGui(), &AccelGUI::lastMoveChanged, [&](const QString& t) { label = t; });
    CHECK(waitFor([&] { return daemon.server->has_subscribers(); }));

    auto* charts = win.charts();
    daemon.server->broadcast({{"type", "EVENT"}, {"x", 30}, {"y", -40}, {"out_x", 60}, {"out_y", -80},
                              {"time_ms", 2.0}, {"dpi_factor", 0.5}, {"normalized", true}});
    CHECK(waitFor([&] { return charts->sensitivity()->firstDot()->count() == 1; }));
    CHECK(label == "Last (x, y): (60, -80) (n)");
    for (auto* chart : {charts->sensitivity(), charts->velocity(), charts->gain()}) {
        CHECK(chart->firstDot()->count() == 1);
        const QPointF dot = chart->firstDot()->points().first();
        CHECK(near(dot.x(), 12.5)); // 50 counts, halved for the DPI, over 2 ms
        CHECK(near(dot.y(), Calculator::pointAt(chart->firstLine()->points(), 12.5).y()));
    }
    charts->setShowLastMove(false);
    CHECK(charts->gain()->firstDot()->count() == 0);
    charts->setShowLastMove(true);
}

static void test_devices(MainWindow& win, FakeDaemon& daemon, QStringList& errors) {
    CHECK(win.accelGui()->devices().size() == 2);
    DeviceMenu menu(win.accelGui()->userSettings(), win.accelGui()->devices());
    CHECK(menu.list()->count() == 2);

    // Mouse A has an entry, under a longer id than the one reported here
    menu.list()->setCurrentRow(0);
    CHECK(menu.overrideCheck()->isChecked() && menu.dpiSpin()->value() == 1600);
    menu.rateSpin()->setValue(1000);

    // Mouse B follows the defaults until overridden
    menu.list()->setCurrentRow(1);
    CHECK(!menu.overrideCheck()->isChecked() && !menu.dpiSpin()->isEnabled());
    menu.defaultDisable()->setChecked(true);
    CHECK(menu.disableCheck()->isChecked());
    menu.overrideCheck()->setChecked(true);
    CHECK(menu.dpiSpin()->isEnabled());
    menu.disableCheck()->setChecked(false);
    menu.dpiSpin()->setValue(800);
    menu.list()->setCurrentRow(0);
    CHECK(menu.dpiSpin()->value() == 1600 && menu.rateSpin()->value() == 1000);

    win.accelGui()->applyWithDevices(menu.result());
    CHECK(errors.isEmpty());
    json saved = daemon.savedJson();
    CHECK(saved["defaultDeviceConfig"]["disable"] == true);
    CHECK(saved["devices"].size() == 3);
    CHECK(saved["devices"][0]["profile"] == "second");
    CHECK(saved["devices"][0]["config"]["minimumTime"] == 0.2);
    CHECK(saved["devices"][0]["config"][RATE_KEY] == 1000);
    CHECK(saved["devices"][1]["name"] == "Unplugged");
    CHECK(saved["devices"][2]["id"] == "HID\\VID_1532&PID_0084");
    CHECK(saved["devices"][2]["profile"] == "default");
    CHECK(saved["profiles"].size() == 2);

    // The daemon applies the new entry to the right mouse
    auto loaded = settings_from_json(saved.dump());
    CHECK(resolve_device(loaded, "Mouse B", 0x1532, 0x0084).config.dpi == 800);
    CHECK(!resolve_device(loaded, "Mouse B", 0x1532, 0x0084).config.disable);
    CHECK(resolve_device(loaded, "Other", 1, 2).config.disable);

    // Clearing the override removes the entry, and only that one
    DeviceMenu again(win.accelGui()->userSettings(), win.accelGui()->devices());
    again.list()->setCurrentRow(0);
    again.overrideCheck()->setChecked(false);
    CHECK(again.disableCheck()->isChecked()); // back to the default
    json result = again.result();
    CHECK(result["devices"].size() == 2 && result["devices"][0]["name"] == "Unplugged");

    // Old short names would otherwise win over the new values
    json legacy = {{"defaultDeviceConfig", {{"dpi", 400}, {"pollingRate", 500}}}, {"devices", json::array()}};
    CHECK(DeviceEntries::defaultConfig(legacy).dpi == 400);
    json rewritten = DeviceEntries::submit(legacy, true, {});
    CHECK(!rewritten["defaultDeviceConfig"].contains("dpi"));
    CHECK(rewritten["defaultDeviceConfig"][DPI_KEY] == 400);

    // Plugging a mouse in reaches the GUI
    {
        std::lock_guard l(daemon.mutex);
        daemon.devices.push_back({{"name", "Mouse C"}, {"id", "HID\\VID_0001&PID_0002"}});
    }
    daemon.server->broadcast({{"type", "DEVICES"}});
    CHECK(waitFor([&] { return win.accelGui()->devices().size() == 3; }));
}

static void test_reset(MainWindow& win, FakeDaemon& daemon, const QString& socket) {
    const json saved = daemon.savedJson();
    CHECK(daemon.profile().accel_x.mode != accel_mode::noaccel);
    win.accelGui()->reset();
    CHECK(daemon.profile().accel_x.mode == accel_mode::noaccel);
    CHECK(near(win.form().sensitivity->value(), 1));
    CHECK(win.form().panel_x->modeCombo()->currentText() == "Off");
    CHECK(daemon.savedJson() == saved);

    // A GUI opened now shows what is in effect, but still knows what is saved
    {
        MainWindow second(nullptr, socket);
        CHECK(waitFor([&] { return second.accelGui()->devices().size() == 3; }));
        CHECK(second.form().panel_x->modeCombo()->currentText() == "Off");
        CHECK(second.accelGui()->userSettings() == saved);
    }

    // Applying afterwards keeps the devices, other profiles and hidden options
    win.accelGui()->apply();
    json after = daemon.savedJson();
    CHECK(after["devices"] == saved["devices"]);
    CHECK(after["profiles"][1] == saved["profiles"][1]);
    CHECK(after["profiles"][0]["L/R output DPI ratio (left sens multiplier)"] == 1.5);
    CHECK(after["profiles"][0][SPEED][HALFLIFE] == 4.0);
}

static void test_themes(const QString& dir) {
    auto schemes = ThemeFiles::load(dir + "/new");
    CHECK(schemes.size() == 5);
    for (const auto& s : schemes)
        if (s.name == "Accented Dark Theme")
            CHECK(s.gradient_buttons && s.primary == QColor(147, 110, 227) && s.control_border == QColor(223, 185, 136));

    // As written by the Windows version: named colours, namespaces, optional alpha
    QFile file(dir + "/windows.xml");
    CHECK(file.open(QIODevice::WriteOnly));
    file.write(R"(<?xml version="1.0" encoding="utf-8"?>
<ColorScheme xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xmlns:xsd="http://www.w3.org/2001/XMLSchema">
  <Name>Mine</Name>
  <ChartBackground Web="AntiqueWhite" />
  <Primary Web="#936EE3" Alpha="128" />
  <OnDisabledControl Web="LightGrey" />
  <SomethingNew><Nested/></SomethingNew>
  <UseAccentGradientsForCheckboxes>true</UseAccentGradientsForCheckboxes>
</ColorScheme>)");
    file.close();
    ColorScheme s;
    CHECK(ThemeFiles::read(file.fileName(), s));
    CHECK(s.name == "Mine" && s.chart_background == QColor(250, 235, 215));
    CHECK(s.primary == QColor(147, 110, 227, 128) && s.on_disabled_control == QColor(211, 211, 211));
    CHECK(s.gradient_check_boxes && !s.gradient_buttons && s.surface == QColor(Qt::black));

    CHECK(file.open(QIODevice::WriteOnly));
    file.write("<ColorScheme><Name>Broken");
    file.close();
    CHECK(!ThemeFiles::read(file.fileName(), s));
}

int main(int argc, char** argv) {
    // Keep the user's own preferences and themes out of it
    QTemporaryDir dir;
    qputenv("XDG_CONFIG_HOME", dir.path().toLocal8Bit());
    qputenv("HOME", dir.path().toLocal8Bit());

    QApplication app(argc, argv);
    app.setApplicationName("rawaccel");
    app.setOrganizationName("rawaccel");
    if (!std::setlocale(LC_CTYPE, "C.UTF-8")) std::setlocale(LC_CTYPE, "");

    test_number_field();
    test_lut_text();
    test_themes(dir.path());

    const QString socket = dir.path() + "/test.sock";
    FakeDaemon daemon(socket.toStdString(), initial_settings());
    MainWindow win(nullptr, socket);
    QStringList errors;
    win.accelGui()->disconnect(&win); // dialogs would block
    QObject::connect(win.accelGui(), &AccelGUI::badInput, [&](const QString& m) { errors << m; });
    QObject::connect(win.accelGui(), &AccelGUI::daemonError, [&](const QString& m) { errors << m; });
    win.show();
    CHECK(waitFor([&] { return win.accelGui()->devices().size() == 2; }));

    CHECK(!win.menuBar()->isNativeMenuBar() && win.menuBar()->isVisible());
    test_apply(win, daemon, errors);
    test_modes(win, daemon, errors);
    test_whole_and_component(win, daemon);
    test_dots(win, daemon);
    test_devices(win, daemon, errors);
    test_reset(win, daemon, socket);

    if (failures == 0) printf("all tests passed\n");
    return failures != 0;
}
