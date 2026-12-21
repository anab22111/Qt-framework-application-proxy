#include <QtTest>
#include <QTcpSocket>
#include <QtEndian>
#include "server.h"
#include "proxy.h"

class ProtocolTest : public QObject
{
    Q_OBJECT

private slots:
    // ---------- PROXY ----------

    // greeting with wrong version (VER = 0x04) -> METHOD_SELECTION 0xFF
    void ProxyWrongVersion()
    {
        qInfo() << "--- Proxy receives SOCKS5_GREETING with wrong version ---";

        Proxy proxy;
        QVERIFY(proxy.StartProxy());

        QTcpSocket sock;
        sock.connectToHost("127.0.0.1", PROXY_PORT);
        QTRY_COMPARE(sock.state(), QAbstractSocket::ConnectedState);

        QByteArray greeting("\x04\x01\x02", 3);
        qInfo().noquote() << "Sending:  " << greeting.toHex(' ');
        sock.write(greeting);
        QTRY_VERIFY(sock.bytesAvailable() >= 2);

        QByteArray reply = sock.readAll();
        qInfo().noquote() << "Received: " << reply.toHex(' ') << "(expected: 05 ff)";
        QCOMPARE(reply, QByteArray("\x05\xFF", 2));
    }

    // client offers method 0x00 -> METHOD_SELECTION 0xFF
    void ProxyNoAcceptableMethod()
    {
        qInfo() << "--- Proxy receives wrong method ---";

        Proxy proxy;
        QVERIFY(proxy.StartProxy());

        QTcpSocket sock;
        sock.connectToHost("127.0.0.1", PROXY_PORT);
        QTRY_COMPARE(sock.state(), QAbstractSocket::ConnectedState);

        QByteArray msg("\x05\x01\x00", 3);
        qInfo().noquote() << "Sending:  " << msg.toHex(' ');
        sock.write(QByteArray(msg));
        QTRY_VERIFY(sock.bytesAvailable() >= 2);

        QByteArray reply = sock.readAll();
        qInfo().noquote() << "Received: " << reply.toHex(' ') << "(expected: 05 ff)";
        QCOMPARE(reply, QByteArray("\x05\xFF", 2));
    }

    // ---------- SERVER ----------

    // FILE_INFO with size MAX_FILE_SIZE + 1 -> FILE_RESPONSE 0x01
    void ServerRejectsTooLargeFile()
    {
        Server server;
        QVERIFY(server.StartServer());

        QByteArray name = "text.bin";
        char size[8];
        qToBigEndian<quint64>(MAX_FILE_SIZE + 1, size);

        QByteArray msg;
        msg.append(char(MSG_FILE_INFO));   // TYPE
        msg.append(char(name.size()));     // NAME_LEN
        msg.append(size, 8);               // FILE_SIZE
        msg.append(name);                  // FILE_NAME

        QTcpSocket sock;
        sock.connectToHost("127.0.0.1", SERVER_PORT);
        QTRY_COMPARE(sock.state(), QAbstractSocket::ConnectedState);

        qInfo().noquote() << "Sending:  " << msg.toHex(' ');
        sock.write(msg);
        QTRY_VERIFY(sock.bytesAvailable() >= 2);

        QCOMPARE(sock.readAll(), QByteArray("\x02\x01", 2));
    }

    // wrong passw -> AUTH_REPLY 0x01
    void ProxyAuthFailed()
    {
        qInfo() << "--- Proxy receives AUTH_REQ with wrong password ---";

        Proxy proxy;
        QVERIFY(proxy.StartProxy());

        QTcpSocket sock;
        sock.connectToHost("127.0.0.1", PROXY_PORT);
        QTRY_COMPARE(sock.state(), QAbstractSocket::ConnectedState);

        // korak 1: greeting
        sock.write(QByteArray("\x05\x01\x02", 3));
        QTRY_VERIFY(sock.bytesAvailable() >= 2);
        QCOMPARE(sock.readAll(), QByteArray("\x05\x02", 2));

        // korak 2: AUTH_REQ | VER | ULEN | "ana" | PLEN | "wrong" |
        QByteArray auth;
        auth.append(char(0x01));
        auth.append(char(3));  auth.append("ana");
        auth.append(char(5));  auth.append("wrong");
        qInfo().noquote() << "Sending:  " << auth.toHex(' ');
        sock.write(auth);
        QTRY_VERIFY(sock.bytesAvailable() >= 2);

        QByteArray reply = sock.readAll();
        qInfo().noquote() << "Received: " << reply.toHex(' ') << "(expected: 01 01)";
        QCOMPARE(reply, QByteArray("\x01\x01", 2));
    }
};

QTEST_MAIN(ProtocolTest)
#include "tst_test.moc"