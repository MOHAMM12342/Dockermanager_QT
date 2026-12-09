#include "MainWindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Dockermanager"));
    app.setApplicationVersion(QStringLiteral("0.1"));

    MainWindow window;
    window.show();

    return app.exec();
}
