#include "server.h"

#include <QDir>
static const QString SAVE_DIR = "received";

Server::Server(QObject *parent) : QObject(parent)
{
    // set : AcceptConnection() will be called whenever there is a new connection
    connect(&listener, &QTcpServer::newConnection, this, &Server::AcceptConnection);
}

Server::~Server()
{
    Cleanup();
    listener.close();
}


bool Server::StartServer()
{
    // Instruction to start listening for incoming connection.
    bool status = listener.listen(QHostAddress::Any, SERVER_PORT);

    // Check if the server did start correctly or not
    if (status == true)
    {
        qDebug() << "Server started. Server now listening on port #" + QString::number(SERVER_PORT);
        QDir().mkpath(SAVE_DIR);
    }
    else
    {
        qDebug() << "Server Start failure:" + listener.errorString();
    }

    return status;
}

void Server::AcceptConnection()
{
    QTcpSocket *newSoc = listener.nextPendingConnection();

    if (state != State::Idle)
    {
        qDebug() << "Connection rejected - server busy";
        newSoc->abort();
        newSoc->deleteLater();
        return;
    }

    // SRV_TCP_ACCEPT
    connectionSoc = newSoc;
    qDebug() << "Client from address" + connectionSoc->peerAddress().toString() + " connected";

    // Set : DataArrived() will be called whenever the data (coming from client) is available
    connect(connectionSoc, &QTcpSocket::readyRead, this, &Server::DataArrived);

    // Set : ClientDisconnected() will be called whenever the connection is closed by the client
    connect(connectionSoc, &QTcpSocket::disconnected, this, &Server::ClientDisconnected);

    state = State::WaitFileInfo;
}

void Server::DataArrived(){
}


void Server::ClientDisconnected(){

    if(state == State::Idle){
        return;
    }

    qDebug() << "Client disconnected";
    Cleanup();
}

void Server::Cleanup(){

    if(file.isOpen()){
        file.close();
        file.remove();
    }


}










