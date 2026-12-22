#include <QCoreApplication>
#include "proxy.h"

int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);
    qSetMessagePattern("[%{time hh:mm:ss.zzz}] [PROXY] %{message}");

    Proxy proxy;
    if (!proxy.StartProxy())
        return EXIT_FAILURE;

    return a.exec();
}