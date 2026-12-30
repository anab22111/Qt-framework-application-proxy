#include <QCoreApplication>
#include <QTextStream>

#include "client.h"

int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);

    // every qDebug() line gets time and program name
    qSetMessagePattern("[%{time hh:mm:ss.zzz}] [CLIENT] %{message}");

    Client client;

    QTextStream cin(stdin);
    QTextStream out(stdout);

    out << "Welcome. Please login.\n";
    out << "Username: " << Qt::flush;
    QString user = cin.readLine().trimmed();
    out << "Password: " << Qt::flush;
    QString pass = cin.readLine().trimmed();
    client.SetCredentials(user, pass);

    // CONNECT_REQ
    client.ConnectToServer();

    return a.exec();
}