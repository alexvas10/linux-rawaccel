#pragma once

#include "AccelGUI.hpp"
#include "Charts/AccelCharts.hpp"
#include "Theming/ColorScheme.hpp"

#include <QAction>
#include <QCloseEvent>
#include <QLabel>
#include <QMainWindow>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr,
                        const QString& socket_path = rawaccel_ipc::SOCKET_PATH);

    AccelGUI*           accelGui() const { return accel_gui_; }
    const SettingsForm& form() const     { return form_; }
    AccelCharts*        charts() const   { return charts_; }

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    SettingsForm form_{};
    AccelGUI*    accel_gui_;
    AccelCharts* charts_;

    QScrollArea* scroll_;
    QLabel*      lock_label_;
    QPushButton* apply_btn_;
    QPushButton* reset_btn_;
    QLabel*      last_move_label_;
    QLabel*      status_label_;

    QTimer*      write_delay_timer_;

    QAction*     vel_gain_act_;
    QAction*     last_move_act_;
    QAction*     log_x_act_;
    QAction*     auto_apply_act_;
    QAction*     device_menu_act_;

    QString      default_style_;
    QPalette     default_palette_;

    QWidget* buildSettingsPanel();
    void setupMenuBar();
    void updateComponentLayout();
    void startWriteDelay(QPushButton* clicked);
    void openDeviceMenu();
    // An empty name selects the desktop's own look.
    void applyTheme(const QString& name, const QList<ColorScheme>& schemes);
};
