#include "MainWindow.h"

#include <QApplication>
#include <QDebug>
#include <mutex>

struct StrNum
{
    int num = 1;
    int count = 2;
};

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    return a.exec();
}
