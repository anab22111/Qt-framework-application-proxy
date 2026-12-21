#ifndef PROXY_H
#define PROXY_H

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QDebug>
#include "protocol.h"
#include <QMap>

class Proxy : public QObject
{
    Q_OBJECT
public:
    explicit Proxy(QObject *parent = nullptr);
    ~Proxy();

    bool StartProxy();

signals:

private slots:
    // client side
    void AcceptConnection();                // newConnection
    void DataArrivedClient();               // readyRead
    void ClientDisconnected();              // disconnected

    void ServerConnected();               // connected
    void DataArrivedServer();               // readyRead
    void ServerConnectionError(QAbstractSocket::SocketError err);             // errorOccurred
    void ServerDisconnected();          // disconnected

private:
    enum class State{
        Idle,
        Method,
        Auth,
        Socks,
        TcpWait,
        Forward
    };

    State state = State::Idle;

    // sockets for connection with client
    QTcpServer socks5Listener;
    QTcpSocket* connectionSocClient = nullptr;

    QHostAddress dstAddr;
    quint16 dstPort = 0;

    // socket for connection with server
    QTcpSocket tcpSocketServer;

    QByteArray bufferClient;

    QMap<QString, QString> users;

    void ConnectToServer(const QHostAddress &addr, quint16 port);

    quint8 CheckGreeting(quint8 ver, const QByteArray &methods);
    quint8 CheckAuth(quint8 ver, const QString &user, const QString &pass);
    quint8 CheckSocksReq(quint8 ver, quint8 cmd, quint8 atyp);
    quint8 MapConnectError(QAbstractSocket::SocketError err);

    void SendAuthReply(quint8 status);
    void SendSocksReply(quint8 rep);
    void SendMethodSelection(quint8 method);

    bool HandleGreeting();
    bool HandleAuthReq();
    bool HandleSocksReq();
    bool ProcessClientMessage();
    void Cleanup();
};

#endif // PROXY_H
