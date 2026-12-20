#ifndef SERVER_H
#define SERVER_H

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QDebug>
#include <QFile>

#include "protocol.h"

class Server : public QObject
{
    Q_OBJECT
public:
    explicit Server(QObject *parent = nullptr);
    ~Server();

    bool StartServer();

private slots:
    // newConnection -> TCP_CONNECT
    void AcceptConnection();

    // Called automatically when data sent by a client is fully available to the server
    void DataArrived();

    // disconnected -> TCP_DISC
    void ClientDisconnected();

private:
    enum class State{Idle, WaitFileInfo, ReceiveData};
    State state = State::Idle;

    // TCP
    QTcpServer listener;
    QTcpSocket* connectionSoc;

    QFile file;                           // file that is written into
    quint64 fileSize = 0;                 // FILE_SIZE from FILE_INFO
    quint64 bytesReceived = 0;            // received from SDL

    quint8 CheckFileInfo(quint64 size, const QString &name);
    void SendFileResponse(quint8 status);      // FILE_ACCEPT / FILE_REJECT
    void SendTransferResponse(quint8 status);  // TRANSFER_SUCCESS / INCOMPLETE
    void Cleanup();

};

#endif // SERVER_H
