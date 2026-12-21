#include <QCoreApplication>
#include "proxy.h"

int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);

    Proxy proxy;
    if (!proxy.StartProxy())
        return EXIT_FAILURE;

    return a.exec();
}