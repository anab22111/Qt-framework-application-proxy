#include <QCoreApplication>
#include <QTextStream>

#include "client.h"

int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);
    Client client;

    // SEND_FILE_REQ: svaki put kad je klijent u C_FILE_IDLE, pitaj za datoteku
    QObject::connect(&client, &Client::ReadyForFile, &client, [&client]() {
        QTextStream cin(stdin);
        client.ListFiles();
        qDebug() << "Enter file name to send:";
        QString name = cin.readLine().trimmed();

        client.SetFileToSend(name);
        client.StartFileTransfer();
    }, Qt::QueuedConnection);

    QTextStream cin(stdin);

    qDebug() << "Username:";
    QString user = cin.readLine().trimmed();
    qDebug() << "Password:";
    QString pass = cin.readLine().trimmed();
    client.SetCredentials(user, pass);

    // CONNECT_REQ
    qDebug() << "Press Enter to connect to server...";
    cin.readLine();
    client.ConnectToServer();

    return a.exec();
}