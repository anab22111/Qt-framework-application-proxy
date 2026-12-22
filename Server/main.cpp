#include <QCoreApplication>
#include "server.h"

int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);
    qSetMessagePattern("[%{time hh:mm:ss.zzz}] [SERVER] %{message}");

    Server server;
    if (!server.StartServer())
        return EXIT_FAILURE;

    return a.exec();
}