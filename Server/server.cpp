#include "server.h"

#include <QDir>
#include <QtEndian>
#include <QStorageInfo>
#include <QCoreApplication>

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
    if (status == true){
        qDebug().noquote() << "Server started. Server now listening on port #" + QString::number(SERVER_PORT);

        saveDir = QString(PROJECT_DIR) + "/../received";
        QDir().mkpath(saveDir);
        qDebug().noquote() << "Files will be saved to:" << saveDir;
    }
    else{
        qDebug().noquote() << "Server Start failure:" + listener.errorString();
    }

    return status;
}

void Server::AcceptConnection()
{
    QTcpSocket *newSoc = listener.nextPendingConnection();

    if (state != State::Idle){
        qDebug().noquote() << "Connection rejected - server busy";
        newSoc->abort();
        newSoc->deleteLater();
        return;
    }

    // SRV_TCP_ACCEPT
    connectionSoc = newSoc;
    qDebug().noquote() << "Client connected from" << QHostAddress(connectionSoc->peerAddress().toIPv4Address()).toString();

    // Set : DataArrived() will be called whenever the data (coming from client) is available
    connect(connectionSoc, &QTcpSocket::readyRead, this, &Server::DataArrived);

    // Set : ClientDisconnected() will be called whenever the connection is closed by the client
    connect(connectionSoc, &QTcpSocket::disconnected, this, &Server::ClientDisconnected);

    state = State::WaitFileInfo;
}

void Server::DataArrived(){

    // store data
    buffer += connectionSoc->readAll();

    while(!buffer.isEmpty() && connectionSoc != nullptr && ProcessMessage()){
        // ProcessMessage() parses messages and calls functions it needs
    }
}

bool Server::ProcessMessage(){
    // choose SDL branch by state and TYPE

    // get type from message
    quint8 type = static_cast<quint8>(buffer[0]);     // buffer[i] is char - signed

    switch(state){
    case State::WaitFileInfo:
        if(type == MSG_FILE_INFO) return HandleFileInfo();
        break;
    case State::ReceiveData:
        if(type == MSG_FILE_DATA) return HandleFileData();
        if(type == MSG_FILE_END) return HandleFileEnd();
        break;
    case State::Idle:
        break;
    }

    qDebug().noquote() << "Unexpected message type" << type << " ignored";
    buffer.clear();
    return false;
}

// | TYPE(1) | NAME_LEN(1) | FILE_SIZE(8) | FILENAME(NAME_LEN) |
bool Server::HandleFileInfo(){
    // in state WaitFileInfo
    // out state WaitFileInfo or ReceiveData

    // check if message header is received
    if(buffer.size() < FILE_INFO_HEADER_LEN) return false;

    // from message header get NAME_LEN and check if FILENAME was received
    quint8 nameLen = static_cast<quint8>(buffer[1]);
    if(buffer.size() < FILE_INFO_HEADER_LEN + nameLen){
        return false;            // message isn't complete
    }

    // parse FILE_INFO
    quint64 size = qFromBigEndian<quint64>(buffer.constData() + 2);
    QString fileName = QString(buffer.mid(FILE_INFO_HEADER_LEN, nameLen));

    qDebug().noquote() << "FILE_INFO bytes:" << buffer.left(FILE_INFO_HEADER_LEN + nameLen).toHex(' ');
    qDebug().noquote() << "FILE_INFO:" << fileName << size << "bytes";

    buffer.remove(0, FILE_INFO_HEADER_LEN + nameLen);

    quint8 status = CheckFileInfo(size, fileName);
    if(status != FILE_ACCEPTED){
        SendFileResponse(status);            // FILE_REJECT(status)
        return true;                // stay in state WaitFileInfo
    }

    // file is accepted, open file and set received to zero
    file.setFileName(saveDir + "/" + fileName);
    if (!file.open(QIODevice::WriteOnly))
    {
        SendFileResponse(FILE_NO_STORAGE);
        return true;
    }

    bytesReceived = 0;
    fileSize = size;
    state = State::ReceiveData;
    SendFileResponse(FILE_ACCEPTED);
    return true;
}

//| TYPE(1) | LENGTH(2) | DATA(LENGTH) |
bool Server::HandleFileData(){
    // in state ReceiveData
    // out ReceiveData

    if(buffer.size() < FILE_DATA_HEADER_LEN){
        return false;
    }

    // get data len
    quint16 dataLen =  qFromBigEndian<quint16>(buffer.constData() + 1);
    if(buffer.size() < FILE_DATA_HEADER_LEN + dataLen){
        return false;
    }

    // write data to file
    file.write(buffer.constData() + FILE_DATA_HEADER_LEN, dataLen);
    bytesReceived += dataLen;
    buffer.remove(0,  FILE_DATA_HEADER_LEN + dataLen);

    return true;    // stays in same state = ReceiveData
}

// | TYPE(1) |
bool Server::HandleFileEnd(){
    // in state ReceiveData
    // out state WaitFileInfo or Idle
    buffer.remove(0, 1);

    // check if bytes received is correct
    if(bytesReceived == fileSize){
        qDebug().noquote() << "Transfer successful:" << file.fileName();
        SendTransferResponse(TRANSFER_SUCCESS);
        file.close();
        state = State::WaitFileInfo;
    }else{
        qDebug().noquote() << "Transfer incomplete:" << bytesReceived << "/" << fileSize;
        SendTransferResponse(TRANSFER_INCOMPLETE);
        Cleanup();
    }

    return true;
}

// procedure CheckFileInfo
quint8 Server::CheckFileInfo(quint64 size, const QString &name){

    if(size > MAX_FILE_SIZE){
        qDebug().noquote() << "File is too large. Rejected!";
        return FILE_TOO_LARGE;
    }

    // check storage
    QStorageInfo storage(QDir::currentPath());
    qint64 available = storage.bytesAvailable();
    if (available < 0 || static_cast<quint64>(available) < size) return FILE_NO_STORAGE;

    // check name
    if(name.isEmpty() || name.startsWith('.')) return FILE_NAME_PROHIBITED;

    for(QChar c : name){
        bool ok = c.isLetterOrNumber() || c == '.' || c == '_' || c == '-';
        if(!ok) return FILE_NAME_PROHIBITED;
    }

    return FILE_ACCEPTED;
}

// | TYPE(1) | STATUS(1) |
void Server::SendFileResponse(quint8 status){
    QByteArray msg;
    msg.append(static_cast<char>(MSG_FILE_RESPONSE));
    msg.append(static_cast<char>(status));
    connectionSoc->write(msg);
}

//| TYPE(1) | STATUS(1) |
void Server::SendTransferResponse(quint8 status){
    QByteArray msg;
    msg.append(static_cast<char>(MSG_TRANSFER_RESPONSE));
    msg.append(static_cast<char>(status));
    connectionSoc->write(msg);
}

void Server::ClientDisconnected(){

    if(state == State::Idle){
        return;
    }

    qDebug().noquote() << "Proxy disconnected";
    Cleanup();
}

// TCP_DISC
// close/delete file, close connection and go to Idle
void Server::Cleanup(){
    state = State::Idle;

    // if in ReceiveData state
    if(file.isOpen()){
        file.close();
        file.remove();
    }

    // check if there is a connection
    if(connectionSoc != nullptr){

        // break connection between slots and signals
        disconnect(connectionSoc, nullptr, this, nullptr);

        // check if TCP connection is closed
        if (connectionSoc->state() == QAbstractSocket::UnconnectedState){

            connectionSoc->deleteLater();               // delete after everything is finished
        }
        else{
            // if there is a connection still - after TRANSFER_RESPONSE
            // close connection
            connect(connectionSoc, &QTcpSocket::disconnected,connectionSoc, &QObject::deleteLater);
            connectionSoc->disconnectFromHost();        // disconnect when everything is sent
        }

        connectionSoc = nullptr;
    }

    buffer.clear();
    fileSize = 0;
    bytesReceived = 0;
}