#include <QApplication>

#include "MainWindow.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("OpenthesiaQt");
    QCoreApplication::setApplicationName("OpenthesiaQt");

    MainWindow w;
    w.show();
    if (argc > 1) w.openMidi(QString::fromLocal8Bit(argv[1]));
    return app.exec();
}
