#include <QCoreApplication>
#include <QTextStream>

#include "client.h"

int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);

    // every qDebug() line gets time and program name
    qSetMessagePattern("[%{time hh:mm:ss.zzz}] [CLIENT] %{message}");

    Client client;

    // SEND_FILE_REQ
    QObject::connect(&client, &Client::ReadyForFile, &client, [&client]() {
        QTextStream cin(stdin);
        QTextStream out(stdout);

        client.ListFiles();
        out << "Enter file name to send: " << Qt::flush;
        QString name = cin.readLine().trimmed();

        // check if server disconnected
        QCoreApplication::processEvents();

        client.SetFileToSend(name);
        client.StartFileTransfer();
    }, Qt::QueuedConnection);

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