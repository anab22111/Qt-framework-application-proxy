#ifndef CLIENT_H
#define CLIENT_H

#include <QObject>
#include <QTcpSocket>
#include <QAbstractSocket>
#include <QHostAddress>
#include <QDebug>
#include <QFile>
#include "protocol.h"

class Client : public QObject
{
    Q_OBJECT
public:
    explicit Client(QObject *parent = nullptr);
    ~Client();

    void ConnectToServer();             // Initiate connection with server, C_IDLE -> C_TCP_WAIT
    void SetFileToSend(const QString &name);
    void StartFileTransfer();
    void ListFiles();
    void SetCredentials(const QString &user, const QString &pass);

signals:

    void NextChunk();               // NEXT_CHUNK - client send it to himself after wvery chunk
    void ReadyForFile();            // in C_FILE_IDLE ready for SEND_FILE_REQ

private slots:
    // This function is called when the connection has been established successfully with the server stated.
    // connected -> TCP_ACCEPT (C_WAIT_TCP)
    void ConnectionEstablished();

    // This function is called if there is an error (or disruption) in the connection
    // errorOccurred -> TCP_CONNECT_ER (C_WAIT_TCP)
    void ConnectionError();

    // This function is called when the data has fully arrived from the server to the client
    void DataArrived();

    void ServerDisconnected();              // Called when server disconnects - TCP_DISC

    void SendNextChunk();               // NEXT_CHUNK in C_FILE_TRANSFER

private:
    enum class State{
        C_IDLE,
        C_WAIT_TCP,
        C_WAIT_METHOD,
        C_WAIT_AUTH,
        C_WAIT_CONNECT_REPLY,
        C_FILE_IDLE,
        C_FILE_STATUS,
        C_FILE_TRANSFER,
        C_FILE_WAIT_RES};

    State state = State::C_IDLE;

    // Variable (socket) to hold the client connection data
    QTcpSocket tcpSocket;
    QByteArray buffer;

    QFile file;
    QString filePath;
    QString fileName;
    QString sendDir;

    void Cleanup();
    bool ProcessMessage();
    bool HandleFileResponse();      // C_FILE_STATUS: FILE_ACCEPT / FILE_REJECT
    bool HandleTransferResponse();  // C_FILE_WAIT_RES: TRANSFER_RESPONSE
    void HandleFileRejection(quint8 status);
    bool HandleAuthReply();
    bool HandleMethodSelection();
    bool HandleConnectReply();
    void SendFileInfo();
    void SendFileData(const QByteArray &chunk);
    void SendFileEnd();
    void SendSocks5Req();
    void SendAuthReq();
    void SendGreeting();

    QString username;
    QString password;

};

#endif // CLIENT_H
