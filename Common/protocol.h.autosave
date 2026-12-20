#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <QtGlobal>   // quint8, quint16, quint64


////////////////////////////////////////////////////////
// NETWORK CONFIGURATION
///////////////////////////////////////////////////////
#define PROXY_ADDRESS    "127.0.0.1"
#define PROXY_PORT       1080U
#define SERVER_ADDRESS   "127.0.0.1"
#define SERVER_PORT      27000U

////////////////////////////////////////////////////////
// SOCKS5 RFC 1928, 1929
///////////////////////////////////////////////////////
constexpr quint8 SOCKS_VERSION = 0x05;
constexpr quint8 AUTH_VERSION = 0X01;

// AUTH_REPLY - STATUS
constexpr quint8 AUTH_SUCCESS = 0x00;
constexpr quint8 AUTH_FAILE = 0x01;

// METHOD_SELECTION - METHODS
constexpr quint8 METHOD_NO_AUTH = 0x00;
constexpr quint8 USER_PASS_METHOD = 0x02;
constexpr quint8 NO_ACCEPTABLE_METHODS = 0xFF;

// SOCKS5_REQ 
constexpr quint8 CMD_CONNECT = 0x01;
constexpr quint8 ATYP_IPV4 = 0x01;    
constexpr quint8 RSV = 0x00;

// SOCKS5_REP
constexpr quint8 REP_SUCCESS = 0x00;
constexpr quint8 REP_GENERAL_FAILURE = 0x01;
constexpr quint8 REP_NETWORK_UNREACHABLE = 0x03;
constexpr quint8 REP_HOST_UNREACHABLE = 0x04;
constexpr quint8 REP_CONNECTION_REFUSED = 0x05;
constexpr quint8 REP_TTL_EXPIRED = 0x06;
constexpr quint8 REP_CMD_NOT_SUPPORTED = 0x07;
constexpr quint8 REP_ATYP_NOT_SUPPORTED = 0x08;


////////////////////////////////////////////////////////
// PROTOCOL FOR FILE TRANSMISSION
///////////////////////////////////////////////////////

// FILE_INFO         | TYPE(1) | NAME_LEN(1) | FILE_SIZE(8) | FILENAME(NAME_LEN) |
// FILE_RESPONSE     | TYPE(1) | STATUS(1) |
// FILE_DATA         | TYPE(1) | LENGTH(2) | DATA(LENGTH) |
// FILE_END          | TYPE(1) |
// TRANSFER_RESPONSE | TYPE(1) | STATUS(1) |


// TYPE VALUES
constexpr quint8 MSG_FILE_INFO = 0x01;
constexpr quint8 MSG_FILE_RESPONSE = 0x02;  // FILE_ACCEPT / FILE_REJECT
constexpr quint8 MSG_FILE_DATA = 0x03;
constexpr quint8 MSG_FILE_END = 0x04;
constexpr quint8 MSG_TRANSFER_RESPONSE = 0x05;

//FILE_RESPONSE - STATUS
constexpr quint8 FILE_ACCEPTED = 0x00;
constexpr quint8 FILE_TOO_LARGE = 0x01;
constexpr quint8 FILE_NO_STORAGE = 0x02;
constexpr quint8 FILE_NAME_PROHIBITED = 0x03;

// TRANSFER_RESPONSE - STATUS
constexpr quint8 TRANSFER_SUCCESS = 0x00;
constexpr quint8 TRANSFER_INCOMPLETE = 0x01;

////////////////////////////////////////////////////////
// 
///////////////////////////////////////////////////////
constexpr int FILE_INFO_HEADER_LEN = 1 + 1 + 8;     // TYPE + NAME_LEN + FILE_SIZE
constexpr int FILE_DATA_HEADER_LEN = 1 + 2;         // TYPE + LENGTH
constexpr int CHUNK_SIZE = 4096;   
constexpr quint64 MAX_FILE_SIZE = 1ULL * 1024 * 1024;     

#endif PROTOCOL_H