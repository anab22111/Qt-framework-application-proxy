#include "proxy.h"

#include <QtEndian>

Proxy::Proxy(QObject *parent)
    : QObject{parent}
{
    // new connection with client
    connect(&socks5Listener, &QTcpServer::newConnection, this, &Proxy::AcceptConnection);

    // connection with server
    connect(&tcpSocketServer, &QTcpSocket::connected,     this, &Proxy::ServerConnected);
    connect(&tcpSocketServer, &QTcpSocket::errorOccurred, this, &Proxy::ServerConnectionError);
    connect(&tcpSocketServer, &QTcpSocket::readyRead,     this, &Proxy::DataArrivedServer);
    connect(&tcpSocketServer, &QTcpSocket::disconnected,  this, &Proxy::ServerDisconnected);

    // allowed users
    users["ana"]   = "ana123";
    users["admin"] = "admin";
}

Proxy::~Proxy()
{
    Cleanup();
    socks5Listener.close();
}

bool Proxy::StartProxy(){

    bool status = socks5Listener.listen(QHostAddress::Any, PROXY_PORT);

    if (status)
        qDebug() << "Proxy started. Listening on port" << PROXY_PORT;
    else
        qDebug().noquote() << "Proxy start failure:" << socks5Listener.errorString();

    return status;
}

// Accept client connection
void Proxy::AcceptConnection(){
    // in state PROXY_IDLE
    // out state PROXY_METHOD

    QTcpSocket *newSoc = socks5Listener.nextPendingConnection();

    if (state != State::Idle)
    {
        qDebug().noquote() << "Connection rejected - proxy busy";
        newSoc->abort();
        newSoc->deleteLater();
        return;
    }

    // TCP_ACCEPT
    connectionSocClient = newSoc;
    qDebug().noquote() << "Client connected from"<< QHostAddress(connectionSocClient->peerAddress().toIPv4Address()).toString();

    connect(connectionSocClient, &QTcpSocket::readyRead,    this, &Proxy::DataArrivedClient);
    connect(connectionSocClient, &QTcpSocket::disconnected, this, &Proxy::ClientDisconnected);

    state = State::Method;
}

void Proxy::DataArrivedClient(){
    // PROXY_FORWARD: forward to server, don't parse message
    if (state == State::Forward)
    {
        tcpSocketServer.write(connectionSocClient->readAll());
        return;
    }

    bufferClient += connectionSocClient->readAll();

    while (!bufferClient.isEmpty() && connectionSocClient != nullptr && ProcessClientMessage())
    {
        // ProcessClientMessage parses message
    }
}

void Proxy::ClientDisconnected(){
    if (state == State::Idle)
        return;

    qDebug().noquote() << "Client disconnected";
    Cleanup();
}

bool Proxy::ProcessClientMessage(){

    switch (state)
    {
    case State::Method: return HandleGreeting();
    case State::Auth:   return HandleAuthReq();
    case State::Socks: return HandleSocksReq();

    case State::TcpWait:
        break;
    case State::Idle:
    case State::Forward:
        break;
    }

    qDebug().noquote() << "Unexpected data from client:" << bufferClient.toHex(' ');
    bufferClient.clear();
    return false;
}

// | VER(1) | NMETHODS(1) | METHODS(NMETHODS) |
bool Proxy::HandleGreeting(){
    // in state PROXY_METHOD
    // out state PROXY_AUTH

    if (bufferClient.size() < 2)
        return false;

    quint8 nMethods = static_cast<quint8>(bufferClient[1]);
    if (bufferClient.size() < 2 + nMethods)
        return false;

    quint8 ver = static_cast<quint8>(bufferClient[0]);
    QByteArray methods = bufferClient.mid(2, nMethods);
    bufferClient.remove(0, 2 + nMethods);

    qDebug().noquote() << "SOCKS5_GREETING: VER" << ver << "METHODS" << methods.toHex(' ');

    quint8 method = CheckGreeting(ver, methods);
    SendMethodSelection(method);

    if (method == USER_PASS_METHOD)
    {
        state = State::Auth;
    }
    else
    {
        if (ver != SOCKS_VERSION)
            qDebug().noquote() << "Unsupported SOCKS version" << ver << "- closing connection";
        else
            qDebug().noquote() << "No acceptable method - closing connection";
        Cleanup();
    }
    return true;
}

// | VER(1) | ULEN(1) | UNAME(ULEN) | PLEN(1) | PASSWD(PLEN) |
bool Proxy::HandleAuthReq(){
    // in state PROXY_AUTH
    // out state PROXY_SOCKS5

    if (bufferClient.size() < 2)
        return false;

    quint8 uLen = static_cast<quint8>(bufferClient[1]);
    if (bufferClient.size() < 2 + uLen + 1)           // + PLEN
        return false;

    quint8 pLen = static_cast<quint8>(bufferClient[2 + uLen]);
    int msgLen = 2 + uLen + 1 + pLen;
    if (bufferClient.size() < msgLen)
        return false;

    quint8 ver   = static_cast<quint8>(bufferClient[0]);
    QString user = QString::fromUtf8(bufferClient.mid(2, uLen));
    QString pass = QString::fromUtf8(bufferClient.mid(2 + uLen + 1, pLen));
    bufferClient.remove(0, msgLen);

    qDebug().noquote() << "AUTH_REQ: user" << user;

    quint8 status = CheckAuth(ver, user, pass);       // procedura
    SendAuthReply(status);                            // AUTH_REPLY(status)

    if (status == AUTH_SUCCESS)
    {
        qDebug().noquote() << "Authentication successful";
        state = State::Socks;
    }
    else
    {
        qDebug().noquote() << "Authentication failed - closing connection";
        Cleanup();
    }
    return true;
}

// | VER(1) | CMD(1) | RSV(1) | ATYP(1) | DST.ADDR(4 za IPv4) | DST.PORT(2) |
bool Proxy::HandleSocksReq(){
    // in state PROXY_SOCKS5
    // out state PROXY_TCP_WAIT

    if (bufferClient.size() < 4)
        return false;

    quint8 ver  = static_cast<quint8>(bufferClient[0]);
    quint8 cmd  = static_cast<quint8>(bufferClient[1]);
    quint8 atyp = static_cast<quint8>(bufferClient[3]);

    const int ipv4ReqLen = 4 + 4 + 2;
    if (atyp == ATYP_IPV4 && bufferClient.size() < ipv4ReqLen)
        return false;

    quint8 rep = CheckSocksReq(ver, cmd, atyp);
    if (rep != REP_SUCCESS)
    {
        qDebug().noquote() << "SOCKS5_REQ rejected, REP =" << rep;
        SendSocksReply(rep);                          // SOCKS5_REP(rep)
        Cleanup();                                    // CLOSE CONNECTION -> PROXY_IDLE
        return true;
    }

    // parse DST.ADDR i DST.PORT
    quint32 ip   = qFromBigEndian<quint32>(bufferClient.constData() + 4);
    quint16 port = qFromBigEndian<quint16>(bufferClient.constData() + 8);
    bufferClient.remove(0, ipv4ReqLen);

    QHostAddress addr(ip);
    qDebug().noquote() << "SOCKS5_REQ: CONNECT" << addr.toString() << port;

    ConnectToServer(addr, port);                      // TCP_CONNECT -> PROXY_TCP_WAIT
    return true;
}

//////////////////////////////
// connection with server
void Proxy::ConnectToServer(const QHostAddress &addr, quint16 port)
{
    tcpSocketServer.connectToHost(addr, port);
    state = State::TcpWait;
}

// PROXY_TCP_WAIT: receive SRV_TCP_ACCEPT
void Proxy::ServerConnected()
{
    if (state != State::TcpWait)
        return;

    qDebug().noquote() << "Connected to server - forwarding started";
    SendSocksReply(REP_SUCCESS);                      // SOCKS5_REP(0x00)
    state = State::Forward;

    // if client already sent something, forward it
    if (!bufferClient.isEmpty())
    {
        tcpSocketServer.write(bufferClient);
        bufferClient.clear();
    }
}

// PROXY_TCP_WAIT: receive SRV_TCP_ER
void Proxy::ServerConnectionError(QAbstractSocket::SocketError err)
{
    // errorOccurred and when server normalyy closes the connection
    // like SRV_TCP_ER only when waiting for connection
    if (state != State::TcpWait)
        return;

    qDebug().noquote() << "Cannot connect to server:" << tcpSocketServer.errorString();
    quint8 rep = MapConnectError(err);
    SendSocksReply(rep);
    Cleanup();
}

void Proxy::DataArrivedServer()
{
    QByteArray data = tcpSocketServer.readAll();

    if (state == State::Forward && connectionSocClient != nullptr)
        connectionSocClient->write(data);
}

void Proxy::ServerDisconnected()
{
    if (state == State::Idle)
        return;

    qDebug().noquote() << "Server disconnected";
    Cleanup();
}


// procedures

// in: SOCKS5_GREETING; out: method
quint8 Proxy::CheckGreeting(quint8 ver, const QByteArray &methods)
{
    if (ver != SOCKS_VERSION)
        return METHOD_NO_ACCEPTABLE;

    if (methods.contains(static_cast<char>(USER_PASS_METHOD)))
        return USER_PASS_METHOD;

    return METHOD_NO_ACCEPTABLE;
}

// in: AUTH_REQ; out: status
quint8 Proxy::CheckAuth(quint8 ver, const QString &user, const QString &pass)
{
    if (ver != AUTH_VERSION)
        return AUTH_FAIL;

    if (users.contains(user) && users.value(user) == pass)
        return AUTH_SUCCESS;

    return AUTH_FAIL;
}

// in: SOCKS5_REQ; out: rep
quint8 Proxy::CheckSocksReq(quint8 ver, quint8 cmd, quint8 atyp)
{
    if (ver != SOCKS_VERSION)
        return REP_GENERAL_FAILURE;

    if (cmd != CMD_CONNECT)
        return REP_CMD_NOT_SUPPORTED;

    if (atyp != ATYP_IPV4)
        return REP_ATYP_NOT_SUPPORTED;

    return REP_SUCCESS;
}

// in: error; out: rep
quint8 Proxy::MapConnectError(QAbstractSocket::SocketError err)
{
    switch (err)
    {
    case QAbstractSocket::ConnectionRefusedError: return REP_CONNECTION_REFUSED;
    case QAbstractSocket::HostNotFoundError:      return REP_HOST_UNREACHABLE;
    case QAbstractSocket::NetworkError:           return REP_NETWORK_UNREACHABLE;
    case QAbstractSocket::SocketTimeoutError:     return REP_TTL_EXPIRED;
    default:                                      return REP_GENERAL_FAILURE;
    }
}


/////////////////////////////
// answers to client

// | VER(1)=0x05 | METHOD(1) |
void Proxy::SendMethodSelection(quint8 method)
{
    QByteArray msg;
    msg.append(static_cast<char>(SOCKS_VERSION));
    msg.append(static_cast<char>(method));
    connectionSocClient->write(msg);
}

// | VER(1)=0x01 | STATUS(1) |
void Proxy::SendAuthReply(quint8 status)
{
    QByteArray msg;
    msg.append(static_cast<char>(AUTH_VERSION));
    msg.append(static_cast<char>(status));
    connectionSocClient->write(msg);
}

// | VER(1) | REP(1) | RSV(1) | ATYP(1) | BND.ADDR(4) | BND.PORT(2) |
void Proxy::SendSocksReply(quint8 rep)
{
    // BND.ADDR / BND.PORT = addr and port towards server
    // if connection is not established send zeros
    quint32 bndAddr = 0;
    quint16 bndPort = 0;
    if (rep == REP_SUCCESS)
    {
        bndAddr = tcpSocketServer.localAddress().toIPv4Address();
        bndPort = tcpSocketServer.localPort();
    }

    char addrBytes[4];
    qToBigEndian<quint32>(bndAddr, addrBytes);
    char portBytes[2];
    qToBigEndian<quint16>(bndPort, portBytes);

    QByteArray msg;
    msg.append(static_cast<char>(SOCKS_VERSION));
    msg.append(static_cast<char>(rep));
    msg.append(static_cast<char>(RSV));
    msg.append(static_cast<char>(ATYP_IPV4));
    msg.append(addrBytes, 4);
    msg.append(portBytes, 2);
    connectionSocClient->write(msg);
}

void Proxy::Cleanup()
{
    // change state, slots called after cleanup see that the state is IDLE and exit
    state = State::Idle;

    // close server socket
    tcpSocketServer.abort();

    // connection with client: ptr from nextPendingConnection needs to be deleted
    if (connectionSocClient != nullptr)
    {
        disconnect(connectionSocClient, nullptr, this, nullptr);

        if (connectionSocClient->state() == QAbstractSocket::UnconnectedState)
        {
            connectionSocClient->deleteLater();
        }
        else
        {
            // send if there is anything left then close
            connect(connectionSocClient, &QTcpSocket::disconnected,connectionSocClient, &QObject::deleteLater);
            connectionSocClient->disconnectFromHost();
        }
        connectionSocClient = nullptr;
    }

    bufferClient.clear();
}

