# Qt Application Proxy (SOCKS5)
 
A client, a SOCKS5 proxy and a file server, written in C++ with the Qt framework.
The client authenticates to the proxy with a username and password, asks it to
connect to the server, and then sends files to the server through the proxy
using a custom file-transfer protocol.
 
## Features
 
- **SOCKS5 proxy** per [RFC 1928](https://www.rfc-editor.org/rfc/rfc1928):
  greeting and method selection, `CONNECT` command, IPv4 addresses, mapping of
  connection errors to SOCKS5 reply codes
- **Username/password authentication** per [RFC 1929](https://www.rfc-editor.org/rfc/rfc1929)
- **Custom file-transfer protocol** over TCP: file announcement, server-side
  checks (size, free space, file name), transfer in 4 KB chunks, check that the
  whole file arrived
- All three programs are **finite state machines** specified with SDL diagrams;
  the scenarios are documented with MSC diagrams
- **Automated tests** (Qt Test): the test program acts as a *Message Factory*,
  sending crafted (including invalid) messages to the proxy and the server and
  checking the replies
 
## Architecture
 
1. The client connects to the proxy and sends a greeting offering method `0x02`
   (username/password).
2. The proxy selects the method, the client sends its credentials, and the
   proxy checks them.
3. The client sends a `CONNECT` request with the server's address; the proxy
   opens a TCP connection to the server and replies.
4. From then on the proxy only forwards bytes, and the client and server
   exchange file-transfer messages.
 
## File-transfer protocol
 
All multi-byte fields are big-endian.
 
| Message | Direction | Format |
|---|---|---|
| `FILE_INFO` | client → server | `TYPE=0x01 (1)` · `NAME_LEN (1)` · `FILE_SIZE (8)` · `FILE_NAME (NAME_LEN)` |
| `FILE_RESPONSE` | server → client | `TYPE=0x02 (1)` · `STATUS (1)` |
| `FILE_DATA` | client → server | `TYPE=0x03 (1)` · `LENGTH (2)` · `DATA (LENGTH)` |
| `FILE_END` | client → server | `TYPE=0x04 (1)` |
| `TRANSFER_RESPONSE` | server → client | `TYPE=0x05 (1)` · `STATUS (1)` |
 
**FILE_RESPONSE status:** `0x00` accepted, `0x01` file too large (limit 1 MB),
`0x02` not enough storage, `0x03` file name not allowed.
 
**TRANSFER_RESPONSE status:** `0x00` file received completely, `0x01` transfer
incomplete (the server deletes the partial file and closes the connection).
 
## Project structure
 
```
Common/     protocol.h – ports, message types, status codes, field sizes
Server/     file server (state machine S_IDLE / S_WAIT_FILE_INFO / S_RECEIVE_DATA)
Proxy/      SOCKS5 proxy (PROXY_IDLE … PROXY_FORWARD)
Client/     client (SOCKS5 phase + file-transfer phase)
Tests/      automated tests (Qt Test)
to_send/    files the client can send
received/   files saved by the server (created automatically)
```
 
## Requirements
 
- Qt 6 (developed with Qt 6.12.1) with the `network` and `testlib` modules
- MinGW 64-bit (or another C++17 compiler)
- Qt Creator with qmake
 
## Building and running
 
1. Open `Server/Server.pro`, `Proxy/Proxy.pro` and `Client/Client.pro` in
   Qt Creator and build them.
2. So that each program gets its own console window: in **Projects → Run**
   check **Run in terminal** for each project, and in
   **Preferences → Terminal** turn off **Use internal terminal**.
3. Start the programs **in this order**: Server, Proxy, Client.
4. In the client window enter a username and password, then the name of a file
   from `to_send/`.
 
Test users defined in the proxy:
 
| Username | Password |
|---|---|
| `ana` | `ana123` |
| `admin` | `admin` |
 
All three programs run on the same machine and use `127.0.0.1`.
The proxy listens on port **1080** and the server on port **27000**.
 
## Tests
 
Open `Tests/Tests.pro` and run it (or **Tools → Tests → Run All Tests**).
Stop the real server and proxy first, because the tests use the same ports.
 
| Test | Checks |
|---|---|
| `ProxyWrongVersion` | greeting with `VER = 0x04` → `METHOD_SELECTION 0xFF` |
| `ProxyNoAcceptableMethod` | client offers only method `0x00` → `METHOD_SELECTION 0xFF` |
| `ProxyAuthFailed` | wrong password → `AUTH_REPLY 0x01` |
| `ServerRejectsTooLargeFile` | `FILE_INFO` with size 1 MB + 1 byte → `FILE_RESPONSE 0x01` |
 
Successful authentication and file transfer through the proxy were tested
manually by running all three programs.
 
## Documentation
 
The [project report](docs/Doc_SOCKS5_proksi.pdf) (PDF, in Serbian)
contains the system architecture, a description of the protocols, SDL diagrams
of all three state machines and their procedures, MSC diagrams of normal
operation and of the test cases, and the test results.
 
## Limitations
 
- The proxy and the server serve one client at a time; other connections are
  rejected while a session is active.
- Only the `CONNECT` command and IPv4 addresses (`ATYP = 0x01`) are supported.
- Users are hard-coded in the proxy.
 

 