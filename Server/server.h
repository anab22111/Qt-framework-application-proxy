#ifndef SERVER_H
#define SERVER_H

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QDebug>

#include "protocol.h"

class Server : public QObject
{
    Q_OBJECT
public:
    explicit Server(QObject *parent = nullptr);
    ~Server();

private slots:
    // Called automatically when a client attempts to connect
    void acceptTheConnection();

    // Called automatically when data sent by a client is fully available to the server
    void respondToConnection();

    // Called automatically when client has closed the connection
    void connectionAboutToClose();

private:
    enum class State{Idle, WaitFileInfo, ReceiveData};
    State state = State::Idle;

    QTcpServer server;

    QTcpSocket* connectionSoc;
};

#endif // SERVER_H
