#include "ClientController.h"
#include "mainwindow.h"

#include <QApplication>

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);

    MainWindow window;
    ClientController controller(&window);
    window.show();

    return application.exec();
}
