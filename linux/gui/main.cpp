#include "MainWindow.hpp"
#include <QApplication>
#include <QIcon>
#include <clocale>

int main(int argc, char** argv) {
    std::setlocale(LC_ALL, "");
    QApplication app(argc, argv);
    app.setApplicationName("rawaccel");
    app.setOrganizationName("rawaccel");
    // Match the installed rawaccel.desktop so compositors pick up its icon
    app.setDesktopFileName("rawaccel");
    app.setWindowIcon(QIcon::fromTheme("rawaccel"));

    MainWindow win;
    win.show();
    return app.exec();
}
