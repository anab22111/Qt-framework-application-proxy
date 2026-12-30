#include "client.h"

#include <QtEndian>
#include <QDir>
#include <QFileInfo>
#include <QTextStream>
#include <QCoreApplication>

Client::Client(QObject *parent)
    : QObject{parent}
{
    connect(&tcpSocket, &QTcpSocket::connected, this, &Client::ConnectionEstablished);

    connect(&tcpSocket, &QTcpSocket::errorOccurred, this, &Client::ConnectionError);

    connect(&tcpSocket, &QTcpSocket::readyRead, this, &Client::DataArrived);

    // TCP_DISC
    connect(&tcpSocket, &QTcpSocket::disconnected, this, &Client::ServerDisconnected);

    connect(this, &Client::NextChunk, this, &Client::SendNextChunk, Qt::QueuedConnection);

    connect(this, &Client::ReadyForFile, this, &Client::AskForFile, Qt::QueuedConnection);

    sendDir = QDir(QString(PROJECT_DIR) + "/../to_send").absolutePath();
}

Client::~Client()
{
    tcpSocket.abort();
    if (file.isOpen()){
        file.close();
    }
}

void Client::ConnectToServer(){
    // in state C_IDLE
    // out state C_WAIT_TCP

    // Attempt to connect to server
    tcpSocket.connectToHost(PROXY_ADDRESS, PROXY_PORT, QIODevice::ReadWrite, QAbstractSocket::IPv4Protocol);

    //Notify user
    qDebug().noquote() << "Connecting to proxy...";

    state = State::WaitTcp;
}

void Client::ConnectionEstablished(){
    // in state C_WAIT_TCP

    qDebug().noquote() << "Connected to proxy.";

    SendGreeting();
    state = State::WaitMethod;
}

void Client::ConnectionError(){

    // erroroccured is signaled when the connection closes normally before disconnected signal
    // check state, only show when error occured when connecting to server
    if (state == State::WaitTcp)
    {
        // TCP_CONNECT_ER
        qDebug().noquote() << "Unable to connect:" << tcpSocket.errorString();
        Cleanup();
    }
}

void Client::ServerDisconnected(){

    // if client closed the connection before disconnected signal the state is already C_IDLE and socket is already closed
    if(state == State::Idle) return;

    qDebug().noquote() << "Connection to proxy closed";
    Cleanup();
}

void Client::DataArrived(){
    // store data
    buffer += tcpSocket.readAll();

    while(!buffer.isEmpty() && ProcessMessage()){
        // ProcessMessage() parses messages and calls functions it needs
    }
}

void Client::StartFileTransfer(){
    // in state C_FILE_IDLE
    // out state C_FILE_STATUS

    if (state != State::FileIdle)
        return;

    if (fileName.isEmpty()){
        qDebug().noquote() << "No file name entered.";
        emit ReadyForFile();          // ask again
        return;
    }

    // OPEN FILE
    file.setFileName(filePath);
    if (!file.open(QIODevice::ReadOnly)){
        qDebug().noquote() << "Cannot open file:" << filePath << "-" << file.errorString();
        emit ReadyForFile();                 // stay in C_FILE_IDLE, ask again
        return;
    }

    qDebug().noquote() << "Sending file:" << QFileInfo(filePath).fileName() << file.size() << "bytes";
    SendFileInfo();
    state = State::FileStatus;
}

bool Client::ProcessMessage(){
    // check with state

    switch(state){
    case State::WaitAuth:
        return HandleAuthReply();
    case State::WaitMethod:
        return HandleMethodSelection();
    case State::WaitConnectRep:
        return HandleConnectReply();
    case State::FileStatus:
        if(static_cast<quint8>(buffer[0]) == MSG_FILE_RESPONSE) return HandleFileResponse();
        break;
    case State::FileWaitRes:
        if(static_cast<quint8>(buffer[0]) == MSG_TRANSFER_RESPONSE) return HandleTransferResponse();
        break;
    case State::Idle:
    case State::WaitTcp:
    case State::FileIdle:
    case State::FileTransfer:
        break;
    }

    qDebug().noquote() << "Unexpected data in this state:" << buffer.toHex(' ');
    buffer.clear();
    return false;
}

//| TYPE(1) | STATUS(1) |
bool Client::HandleFileResponse(){

    if(buffer.size() < 2) return false;             // check if the whole message arrived

    quint8 status = static_cast<quint8>(buffer[1]);             // get status
    buffer.remove(0, 2);

    if(status == FILE_ACCEPTED){
        // change state and get chunk of file
        state = State::FileTransfer;
        emit NextChunk();
    }else{
        HandleFileRejection(status);
    }

    return true;
}

// | TYPE(1) | STATUS(1) |
bool Client::HandleTransferResponse(){

    if(buffer.size() < 2) return false;

    quint8 status = static_cast<quint8>(buffer[1]);
    buffer.remove(0, 2);

    if(status == TRANSFER_SUCCESS){
        // close file and chnage state to C_FILE_IDLE
        qDebug().noquote() << "File successfully transfered!\n";
        file.close();
        state = State::FileIdle;
        emit ReadyForFile();    // ready for new file
    }else{
        qDebug().noquote() << "Transfer incomplete.";
        Cleanup();
    }

    return true;
}

//| VER(1)=0x01 | STATUS(1) |
bool Client::HandleAuthReply()
{
    if (buffer.size() < 2) return false;

    quint8 ver    = static_cast<quint8>(buffer[0]);
    quint8 status = static_cast<quint8>(buffer[1]);
    buffer.remove(0, 2);

    if (ver == AUTH_VERSION && status == AUTH_SUCCESS){

        qDebug().noquote() << "Authentication successful";
        SendSocks5Req();
        state = State::WaitConnectRep;
    }else{

        qDebug().noquote() << "Authentication failed";
        Cleanup();
    }
    return true;
}

// | VER(1)=0x05 | CMD(1)=0x01 | RSV(1)=0x00 | ATYP(1)=0x01 | DST.ADDR(4) | DST.PORT(2) |
void Client::SendSocks5Req(){

    quint32 ip = QHostAddress(SERVER_ADDRESS).toIPv4Address();

    char addrBytes[4];
    qToBigEndian<quint32>(ip, addrBytes);

    char portBytes[2];
    qToBigEndian<quint16>(static_cast<quint16>(SERVER_PORT), portBytes);

    QByteArray msg;
    msg.append(static_cast<char>(SOCKS_VERSION));
    msg.append(static_cast<char>(CMD_CONNECT));
    msg.append(static_cast<char>(RSV));
    msg.append(static_cast<char>(ATYP_IPV4));
    msg.append(addrBytes, 4);
    msg.append(portBytes, 2);
    tcpSocket.write(msg);
}

// | VER(1)=0x05 | METHOD(1) |
bool Client::HandleMethodSelection()
{
    if (buffer.size() < 2) return false;

    quint8 ver    = static_cast<quint8>(buffer[0]);
    quint8 method = static_cast<quint8>(buffer[1]);
    buffer.remove(0, 2);

    if (ver == SOCKS_VERSION && method == USER_PASS_METHOD){

        qDebug().noquote() << "Greeting and method accepted.";
        SendAuthReq();
        state = State::WaitAuth;
    }else{

        qDebug().noquote() << "Method not supported.";
        Cleanup();
    }
    return true;
}

// | VER(1)=0x01 | ULEN(1) | UNAME(ULEN) | PLEN(1) | PASSWD(PLEN) |
void Client::SendAuthReq(){
    QByteArray uname = username.toUtf8();
    QByteArray passwd = password.toUtf8();

    QByteArray msg;
    msg.append(static_cast<char>(AUTH_VERSION));
    msg.append(static_cast<char>(uname.size()));
    msg.append(uname);
    msg.append(static_cast<char>(passwd.size()));
    msg.append(passwd);
    tcpSocket.write(msg);
}

// | VER(1) | REP(1) | RSV(1) | ATYP(1) | BND.ADDR | BND.PORT(2) |
bool Client::HandleConnectReply(){
    if (buffer.size() < 4) return false;

    quint8 ver  = static_cast<quint8>(buffer[0]);
    quint8 rep  = static_cast<quint8>(buffer[1]);
    quint8 atyp = static_cast<quint8>(buffer[3]);

    if (atyp != ATYP_IPV4){
        qDebug().noquote() << "Unsupported address type in reply:" << atyp;
        Cleanup();
        return true;
    }

    // check if addr and port is received
    const int replyLen = 4 + 4 + 2;
    if (buffer.size() < replyLen) return false;
    buffer.remove(0, replyLen);

    if(ver == SOCKS_VERSION && rep == REP_SUCCESS){
        qDebug().noquote() << "Connected to server through proxy";
        state = State::FileIdle;
        emit ReadyForFile();
    }else{
    qDebug().noquote() << "Proxy could not connect to server, REP =" << rep;
    Cleanup();
    }
    return true;
}

void Client::SetCredentials(const QString &user, const QString &pass){
    username = user;
    password = pass;
}

// | VER(1)=0x05 | NMETHODS(1) | METHODS(NMETHODS) |
void Client::SendGreeting(){
    QByteArray msg;
    msg.append(static_cast<char>(SOCKS_VERSION));
    msg.append(static_cast<char>(1));
    msg.append(static_cast<char>(USER_PASS_METHOD));
    tcpSocket.write(msg);
}

void Client::HandleFileRejection(quint8 status){

    switch(status){
    case FILE_TOO_LARGE:
        qDebug().noquote() << "File rejected. File exceeds maximum file size.";
        break;
    case FILE_NO_STORAGE:
        qDebug().noquote() << "File rejected. Server has no storage left for this file.";
        break;
    case FILE_NAME_PROHIBITED:
        qDebug().noquote() << "File rejected. File name can't start with . and can only have letters, numbers, _, . and -.";
        break;
    default:
        qDebug().noquote() << "File rejected, status" << status;
    }

    // close file and change state to C_FILE_IDLE
    file.close();
    state = State::FileIdle;
    emit ReadyForFile();   // ready for next try
}

void Client::SendNextChunk()
{
    // check state, maybe there was break in connection
    if (state != State::FileTransfer) return;

    QByteArray chunk = file.read(CHUNK_SIZE);

    if (chunk.isEmpty()) {
        // if all the data is sent, send file_end message and change state
        SendFileEnd();
        state = State::FileWaitRes;
        return;
    }

    SendFileData(chunk);
    emit NextChunk();
}

// | TYPE(1) | LENGTH(2) | DATA(LENGTH) |
void Client::SendFileData(const QByteArray &chunk){
    QByteArray msg;

    char lenBytes[2];
    qToBigEndian<quint16>(static_cast<quint16>(chunk.size()), lenBytes);

    msg.append(static_cast<char>(MSG_FILE_DATA));
    msg.append(lenBytes, 2);
    msg.append(chunk);

    tcpSocket.write(msg);
}

// | TYPE(1) | NAME_LEN(1) | FILE_SIZE(8) | FILENAME(NAME_LEN) |
void Client::SendFileInfo(){

    QByteArray nameBytes = fileName.toUtf8();

    char sizeBytes[8];
    qToBigEndian<quint64>(static_cast<quint64>(file.size()), sizeBytes);

    QByteArray msg;
    msg.append(static_cast<char>(MSG_FILE_INFO));      // TYPE
    msg.append(static_cast<char>(nameBytes.size()));   // NAME_LEN
    msg.append(sizeBytes, 8);                          // FILE_SIZE
    msg.append(nameBytes);                             // FILENAME

    tcpSocket.write(msg);
}

// | TYPE(1) |
void Client::SendFileEnd(){
    QByteArray msg;

    msg.append(static_cast<char>(MSG_FILE_END));
    tcpSocket.write(msg);
}

// SEND_FILE_REQ
void Client::SetFileToSend(const QString &name){
    filePath = sendDir + "/" + name;
    fileName = name;
}

void Client::Cleanup(){
    // change state to C_IDLE
    state = State::Idle;

    if(file.isOpen()){
        file.close();
    }

    tcpSocket.abort();           // end connection with proxy
    buffer.clear();

    QCoreApplication::quit();
}

void Client::ListFiles()
{
    QStringList files = QDir(sendDir).entryList(QDir::Files);

    QTextStream out(stdout);
    out << "\nFiles available to send:\n";
    for (const QString &f : files)
        out << "   " << f << "\n";
}

// SEND_FILE_REQ
void Client::AskForFile()
{
    QTextStream cin(stdin);
    QTextStream out(stdout);

    ListFiles();
    out << "Enter file name to send: " << Qt::flush;
    QString name = cin.readLine().trimmed();

    // check if server disconnected while waiting for input
    QCoreApplication::processEvents();

    SetFileToSend(name);
    StartFileTransfer();
}
