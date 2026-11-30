// TcpClient.h / TcpServer -- the overlapped-I/O TCP transport a Connection / Service use when `useTcp` is set.
//
// TcpClient (original object 0x3C bytes):  +0 WSA event (the connect notification; -1 for an accepted client)  +4 SOCKET  +0xC the I/O completion port  +0x10 pending
// send ByteStream (its size at +0x24)  +0x28 Connection *  +0x2C reference count  +0x30 connected  +0x31 owns the completion port (a client that connected
// itself; an accepted client shares its server's port)  +0x34 time of the last send / keepalive (Clock::lastFrameTimeMs)  +0x38 bind port.
//   TcpClient(address, port): a non blocking socket (SO_REUSEADDR, TCP_NODELAY), WSAConnect, WSAEventSelect(FD_CONNECT), its own completion port
//   TcpClient(completionPort): the accepted flavour (the server's AcceptEx socket, associated with the server's port)
//   destructor body; release (a connected client first tells NetworkHandler::onTerminate); addRef
//   connect notification (WSAEnumNetworkEvents); connected (post the first receive, flush the pending bytes, Connection::onConnectionOpened)
//   data received (post the next receive, Connection::receive); post a receive; post a send (if connected)
//   send: the 4 byte length and the data are appended to the pending stream, which goes out at tcpMinimumFrame bytes or with flushPendingWrites
//   flushPendingWrites (every client with bytes pending); update; checkKeepalive (a zero length frame once a second)
//   install (WSAStartup); remove (every client, WSACleanup)
// TcpServer:  +0 listening SOCKET  +4 completion port  +8 vector of the accepted clients  +0x14 bind address  +0x20 bind port  +0x24 Service *
//   ctor (socket, bind, getsockname, listen(0x100), one AcceptEx); dtor; post an AcceptEx; update (accept, send and
//   receive completions); getBindPort; onConnectionClosed (empty); the pool of I/O operations (acquire / release)
//
// Differences from the binary that no caller can see: the QOS arguments of WSAConnect are NULL (the original passes zeroed blocks); the pending-send buffer is
// copied into the operation (the original reuses its stream while WSASend may still read it); a destroyed client is erased from the pending-write registry
// (the original keeps a registry of destroyed pointers instead, which can hide a new client allocated at the same address); the accepted-client constructor does
// not post the receive that the original posts on the still unconnected AcceptEx socket (it fails with WSAENOTCONN and only loses a pooled operation); the
// server's vector of accepted clients (write only in the original) is not kept; the completion of an operation of an already destroyed client is dropped.
#ifndef SWG_NETWORK_CONNECTION_TCPCLIENT_H
#define SWG_NETWORK_CONNECTION_TCPCLIENT_H

#include "ByteStream.h"

#include <cstdint>
#include <string>

class Connection;
class Service;
class TcpServer;

class TcpClient
{
public:
    TcpClient(const std::string &address, unsigned short port);
    ~TcpClient();

    static void install();
    static void remove();
    void send(const unsigned char *const buffer, const int length);
    unsigned short getBindPort() const;
    std::string const &getRemoteAddress() const;                     // a static empty string: the object stores no remote address
    unsigned short getRemotePort() const;
    void setPendingSendAllocatedSizeLimit(unsigned int limit);

    // only used by clients
    void update();
    static void flushPendingWrites();

    void addRef();
    void release();
    void setConnection(Connection *);
    void checkKeepalive();

    // test access
    static int getClientCountForTesting();
    int getRefCountForTesting() const { return m_refCount; }
    bool isConnectedForTesting() const { return m_connected; }
    int getPendingSendSizeForTesting() const { return static_cast<int>(m_pendingSend.getSize()); }

private:
    friend class TcpServer;

    struct Accepted {};
    TcpClient(void *completionPort, const Accepted &);

    TcpClient &operator=(const TcpClient &rhs);
    TcpClient(const TcpClient &source);

    void connectNotification();                                      // WSAEnumNetworkEvents on the connect event
    void onConnected();
    void onDisconnected();                                           // connected := false, NetworkHandler::onTerminate
    void onData(const unsigned char *data, unsigned int length);
    void postReceive();
    void postSend(const unsigned char *data, unsigned int length);
    void flushPending();
    void queueKeepaliveFrame();                                      // the shared tail of update / checkKeepalive: registry + a zero length frame

    void *m_event;                      // +0   WSAEVENT, 0 / (HANDLE)-1 once closed or for an accepted client
    uintptr_t m_socket;                 // +4   SOCKET
    void *m_completionPort;             // +0xC
    Archive::ByteStream m_pendingSend;  // +0x10
    Connection *m_connection;           // +0x28
    int m_refCount;                     // +0x2C
    bool m_connected;                   // +0x30
    bool m_ownsCompletionPort;          // +0x31
    int m_lastSendTime;                 // +0x34
    unsigned short m_bindPort;          // +0x38
    unsigned int m_pendingSendAllocatedSizeLimit;
};

class TcpServer
{
public:
    TcpServer(Service *service, const std::string &bindAddress, unsigned short port);
    ~TcpServer();
    unsigned short getBindPort() const;
    void onConnectionClosed(TcpClient *client);
    void update();

private:
    TcpServer &operator=(const TcpServer &rhs);
    TcpServer(const TcpServer &source);

    void postAccept();

    uintptr_t m_socket;                 // +0
    void *m_completionPort;             // +4
    std::string m_bindAddress;          // +0x14
    unsigned short m_bindPort;          // +0x20
    Service *m_service;                 // +0x24
};

#endif
