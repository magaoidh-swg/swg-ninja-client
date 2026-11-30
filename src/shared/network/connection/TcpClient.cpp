// TcpClient.cpp -- see TcpClient.h for the object layouts and the differences from the binary that are invisible to callers.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <mswsock.h>
#include <windows.h>

#include "TcpClient.h"

#include "Address.h"
#include "Clock.h"
#include "ConfigSharedNetwork.h"
#include "Connection.h"
#include "NetworkHandler.h"
#include "NetworkSupport.h"
#include "Service.h"

#include <algorithm>
#include <cstring>
#include <set>
#include <vector>

namespace
{
    // the pooled I/O operations (acquire, release)
    // The original is a 0x30 byte block: the OVERLAPPED, +0x14 the AcceptEx output buffer, +0x18 the byte count, +0x1C the kind (1 accept, 2 send, 3 receive),
    // +0x20 the server, +0x24 the client, +0x28 / +0x2C the WSABUF of the receive (0x400 bytes, allocated once per operation).
    enum OperationKind { OK_none = 0, OK_accept = 1, OK_send = 2, OK_receive = 3 };

    struct Operation
    {
        OVERLAPPED overlapped;
        void *acceptBuffer;                  // +0x14
        DWORD transferred;                   // +0x18
        int kind;                            // +0x1C
        TcpServer *server;                   // +0x20
        TcpClient *client;                   // +0x24
        std::vector<char> receiveBuffer;     // +0x28 / +0x2C (0x400 bytes)
        std::vector<char> sendCopy;          // the bytes of a WSASend in flight
    };

    std::vector<Operation *> s_freeOperations;
    std::vector<Operation *> s_allOperations;      // never freed, like the original

    Operation *acquireOperation()
    {
        if (!s_freeOperations.empty())
        {
            Operation *const op = s_freeOperations.back();
            s_freeOperations.pop_back();
            return op;
        }
        Operation *const op = new Operation();
        std::memset(&op->overlapped, 0, sizeof(op->overlapped));
        op->acceptBuffer = 0;
        op->transferred = 0;
        op->kind = OK_none;
        op->server = 0;
        op->client = 0;
        op->receiveBuffer.assign(0x400, 0);
        s_allOperations.push_back(op);
        return op;
    }

    // clears the OVERLAPPED, the accept buffer, the byte count, the server and the client (the kind keeps its value) and returns the operation to the pool
    void releaseOperation(Operation *op)
    {
        std::memset(&op->overlapped, 0, sizeof(op->overlapped));
        op->acceptBuffer = 0;
        op->transferred = 0;
        op->server = 0;
        op->client = 0;
        op->sendCopy.clear();
        s_freeOperations.push_back(op);
    }

    // ---- the registries -------------------------------------------------------------------------------------------------------------------------------------
    std::set<TcpClient *> s_clients;                // every client that exists (walks it)
    std::set<TcpClient *> s_pendingWriteClients;    // the clients with bytes pending (walks it)

    std::string &emptyString()                      // function-local static
    {
        static std::string s_empty;
        return s_empty;
    }

    int protocolNumber()                            // getprotobyname("tcp") (the string), looked up once; -1: unknown
    {
        static int s_protocol = -2;
        if (s_protocol == -2)
        {
            const protoent *const entry = getprotobyname("tcp");
            s_protocol = entry ? static_cast<int>(entry->p_proto) : -1;
        }
        return s_protocol;
    }

    SOCKET createTcpSocket()
    {
        const int protocol = protocolNumber();
        if (protocol < 0)
            return INVALID_SOCKET;
        return WSASocketA(AF_INET, SOCK_STREAM, protocol, 0, 0, WSA_FLAG_OVERLAPPED);
    }

    void setOptions(SOCKET s)
    {
        const char one = 1;
        setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, 1);
        setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &one, 1);
        u_long nonBlocking = 1;
        ioctlsocket(s, FIONBIO, &nonBlocking);
    }

    int nowMs() { return static_cast<int>(Clock::lastFrameTimeMs()); }   // the low 32 bits
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// TcpClient

// the connecting flavour
TcpClient::TcpClient(const std::string &address, unsigned short port)
    : m_event(INVALID_HANDLE_VALUE)
    , m_socket(static_cast<uintptr_t>(INVALID_SOCKET))
    , m_completionPort(INVALID_HANDLE_VALUE)
    , m_pendingSend()
    , m_connection(0)
    , m_refCount(0)
    , m_connected(false)
    , m_ownsCompletionPort(true)
    , m_lastSendTime(0)
    , m_bindPort(0)
    , m_pendingSendAllocatedSizeLimit(0)
{
    const SOCKET s = createTcpSocket();
    m_socket = static_cast<uintptr_t>(s);
    if (s != INVALID_SOCKET)
    {
        const Address remote(address, port);                                       // resolves the name
        setOptions(s);                                                             // SO_REUSEADDR, TCP_NODELAY, FIONBIO
        WSAConnect(s, reinterpret_cast<const sockaddr *>(&remote.getSockAddr4()), 0x10, 0, 0, 0, 0);
        m_event = WSACreateEvent();
        WSAEventSelect(s, static_cast<WSAEVENT>(m_event), FD_CONNECT);
        m_completionPort = CreateIoCompletionPort(reinterpret_cast<HANDLE>(s), 0, 0, 0);
        sockaddr_in local;
        int length = static_cast<int>(sizeof(local));
        if (getsockname(s, reinterpret_cast<sockaddr *>(&local), &length) == 0)
            m_bindPort = ntohs(local.sin_port);
    }
    s_clients.insert(this);
}

// the accepted flavour: the socket AcceptEx will connect, associated with the server's completion port
TcpClient::TcpClient(void *completionPort, const Accepted &)
    : m_event(INVALID_HANDLE_VALUE)
    , m_socket(static_cast<uintptr_t>(INVALID_SOCKET))
    , m_completionPort(INVALID_HANDLE_VALUE)
    , m_pendingSend()
    , m_connection(0)
    , m_refCount(0)
    , m_connected(false)
    , m_ownsCompletionPort(false)
    , m_lastSendTime(0)
    , m_bindPort(0)
    , m_pendingSendAllocatedSizeLimit(0)
{
    const SOCKET s = createTcpSocket();
    m_socket = static_cast<uintptr_t>(s);
    if (s != INVALID_SOCKET)
    {
        setOptions(s);
        sockaddr_in local;
        int length = static_cast<int>(sizeof(local));
        if (getsockname(s, reinterpret_cast<sockaddr *>(&local), &length) == 0)
            m_bindPort = ntohs(local.sin_port);
        m_completionPort = CreateIoCompletionPort(reinterpret_cast<HANDLE>(s), completionPort, 0, 0);
        // follows here in the original (a receive on the not yet connected socket: WSAENOTCONN); omitted, see TcpClient.h
    }
    s_clients.insert(this);
}

// the destructor body: leaves the registries, closes the socket, closes the completion port when the client owns it
TcpClient::~TcpClient()
{
    s_clients.erase(this);
    s_pendingWriteClients.erase(this);
    if (m_socket != static_cast<uintptr_t>(INVALID_SOCKET))
        closesocket(static_cast<SOCKET>(m_socket));
    if (m_ownsCompletionPort && m_completionPort != 0 && m_completionPort != INVALID_HANDLE_VALUE)
        CloseHandle(m_completionPort);
    if (m_event != 0 && m_event != INVALID_HANDLE_VALUE)
        CloseHandle(m_event);
}

// WSAStartup(2.2); the original also zeroes the two QOS blocks it passes to WSAConnect
void TcpClient::install()
{
    WSADATA wsaData;
    WSAStartup(0x202, &wsaData);
}

// destroys every client that still exists (no disconnect notification), then WSACleanup
void TcpClient::remove()
{
    while (!s_clients.empty())
    {
        TcpClient *const client = *s_clients.begin();
        s_clients.erase(s_clients.begin());
        client->m_connection = 0;
        delete client;
    }
    s_pendingWriteClients.clear();
    WSACleanup();
}

unsigned short TcpClient::getBindPort() const { return m_bindPort; }

std::string const &TcpClient::getRemoteAddress() const { return emptyString(); }

unsigned short TcpClient::getRemotePort() const { return 0; }

void TcpClient::setPendingSendAllocatedSizeLimit(unsigned int limit) { m_pendingSendAllocatedSizeLimit = limit; }

void TcpClient::addRef() { ++m_refCount; }

// the last reference: a connected client first reports its end to the network handler
void TcpClient::release()
{
    if (--m_refCount < 1)
    {
        if (m_connected)
            onDisconnected();
        delete this;
    }
}

void TcpClient::setConnection(Connection *c) { m_connection = c; }

void TcpClient::onDisconnected()
{
    m_connected = false;
    if (m_connection)
        NetworkHandler::onTerminate(m_connection);
}

void TcpClient::onConnected()
{
    m_connected = true;
    postReceive();
    flushPending();
    if (m_connection)
        m_connection->onConnectionOpened();     // vtable slot 5 (+0x14)
}

// the next receive is posted before the bytes are handed to the connection
void TcpClient::onData(const unsigned char *data, unsigned int length)
{
    postReceive();
    if (m_connection)
        m_connection->receive(data, static_cast<int>(length));
}

// WSARecv into a fresh pooled operation (kind 3, 0x400 bytes); a failure is not reported
void TcpClient::postReceive()
{
    Operation *const op = acquireOperation();
    op->kind = OK_receive;
    op->client = this;
    WSABUF buffer;
    buffer.len = static_cast<ULONG>(op->receiveBuffer.size());
    buffer.buf = op->receiveBuffer.data();
    DWORD flags = 0;
    WSARecv(static_cast<SOCKET>(m_socket), &buffer, 1, &op->transferred, &flags, &op->overlapped, 0);
}

// WSASend of the given bytes through a pooled operation (kind 2); an error other than WSA_IO_PENDING (0x3E5) ends the connection
void TcpClient::postSend(const unsigned char *data, unsigned int length)
{
    Operation *const op = acquireOperation();
    op->kind = OK_send;
    op->client = this;
    op->sendCopy.assign(reinterpret_cast<const char *>(data), reinterpret_cast<const char *>(data) + length);
    WSABUF buffer;
    buffer.len = static_cast<ULONG>(op->sendCopy.size());
    buffer.buf = op->sendCopy.data();
    if (WSASend(static_cast<SOCKET>(m_socket), &buffer, 1, &op->transferred, 0, &op->overlapped, 0) == SOCKET_ERROR && WSAGetLastError() != WSA_IO_PENDING)
        onDisconnected();
}

// a connected client with bytes pending sends them all and empties the stream
void TcpClient::flushPending()
{
    if (m_connected && m_pendingSend.getSize() != 0)
    {
        postSend(m_pendingSend.getBuffer(), static_cast<unsigned int>(m_pendingSend.getSize()));
        m_pendingSend.clear();
    }
}

// [length][data] is appended to the pending stream; the stream goes out when it reaches tcpMinimumFrame bytes
void TcpClient::send(const unsigned char *const buffer, const int length)
{
    if (length == 0)
        return;
    m_lastSendTime = nowMs();
    s_pendingWriteClients.insert(this);
    const unsigned int size = static_cast<unsigned int>(length);
    m_pendingSend.put(&size, 4);
    m_pendingSend.put(buffer, static_cast<size_t>(length));
    if (ConfigSharedNetwork::getTcpMinimumFrame() <= static_cast<int>(m_pendingSend.getSize()))
        flushPending();
}

// every client of the pending-write registry sends what it has; the registry is emptied
void TcpClient::flushPendingWrites()
{
    const std::vector<TcpClient *> clients(s_pendingWriteClients.begin(), s_pendingWriteClients.end());
    for (std::vector<TcpClient *>::const_iterator i = clients.begin(); i != clients.end(); ++i)
        if (s_pendingWriteClients.find(*i) != s_pendingWriteClients.end())
            (*i)->flushPending();
    s_pendingWriteClients.clear();
}

// the common part of update and checkKeepalive: this client joins the pending-write registry and a zero length frame is queued
void TcpClient::queueKeepaliveFrame()
{
    s_pendingWriteClients.insert(this);
    const unsigned int zero = 0;
    m_pendingSend.put(&zero, 4);
}

// at most once per second (the last send / keepalive time is the reference)
void TcpClient::checkKeepalive()
{
    const int now = nowMs();
    if (static_cast<unsigned int>(now - m_lastSendTime) < 0x3E9u)
        return;
    m_lastSendTime = now;
    queueKeepaliveFrame();
}

// an FD_CONNECT notification: success closes the event and the client is connected, an error ends it
void TcpClient::connectNotification()
{
    if (m_event == 0 || m_event == INVALID_HANDLE_VALUE)
        return;
    WSANETWORKEVENTS events;
    if (WSAEnumNetworkEvents(static_cast<SOCKET>(m_socket), static_cast<WSAEVENT>(m_event), &events) != SOCKET_ERROR && events.lNetworkEvents == FD_CONNECT)
    {
        if (events.iErrorCode[FD_CONNECT_BIT] == 0)
        {
            CloseHandle(m_event);
            m_event = INVALID_HANDLE_VALUE;
            onConnected();
        }
        else
            onDisconnected();
    }
}

// a connected client queues its keepalive frame (at most once per second); an unconnected one looks at its connect event; then every completion of
// its own port is consumed: a finished send or a receive that carried bytes continues the loop, anything else ends it (a receive of zero bytes is not acted upon)
void TcpClient::update()
{
    if (m_connected)
    {
        const int now = nowMs();
        if (static_cast<unsigned int>(now - m_lastSendTime) > 1000u)
        {
            m_lastSendTime = now;
            queueKeepaliveFrame();
        }
    }
    if (!m_connected)
        connectNotification();

    for (;;)
    {
        DWORD bytes = 0;
        ULONG_PTR key = 0;
        LPOVERLAPPED overlapped = 0;
        if (!GetQueuedCompletionStatus(m_completionPort, &bytes, &key, &overlapped, 0) || !overlapped)
            return;
        Operation *const op = reinterpret_cast<Operation *>(overlapped);
        bool again = false;
        if (op->kind == OK_send)
            again = true;
        else if (op->kind == OK_receive && op->client && bytes != 0)
        {
            op->client->onData(reinterpret_cast<const unsigned char *>(op->receiveBuffer.data()), bytes);
            again = true;
        }
        releaseOperation(op);
        if (!again)
            return;
    }
}

int TcpClient::getClientCountForTesting() { return static_cast<int>(s_clients.size()); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// TcpServer

TcpServer::TcpServer(Service *service, const std::string &bindAddress, unsigned short port)
    : m_socket(static_cast<uintptr_t>(INVALID_SOCKET))
    , m_completionPort(INVALID_HANDLE_VALUE)
    , m_bindAddress(bindAddress)
    , m_bindPort(port)
    , m_service(service)
{
    const SOCKET s = createTcpSocket();
    m_socket = static_cast<uintptr_t>(s);
    if (s != INVALID_SOCKET)
    {
        m_completionPort = CreateIoCompletionPort(reinterpret_cast<HANDLE>(s), 0, 0, 0);
        const Address local(bindAddress, port);
        if (bind(s, reinterpret_cast<const sockaddr *>(&local.getSockAddr4()), 0x10) == 0)
        {
            sockaddr_in bound;
            int length = static_cast<int>(sizeof(bound));
            getsockname(s, reinterpret_cast<sockaddr *>(&bound), &length);
            m_bindPort = ntohs(bound.sin_port);
            listen(s, 0x100);
            postAccept();
        }
    }
}

TcpServer::~TcpServer()
{
    if (m_socket != static_cast<uintptr_t>(INVALID_SOCKET))
        closesocket(static_cast<SOCKET>(m_socket));
    if (m_completionPort != 0 && m_completionPort != INVALID_HANDLE_VALUE)
        CloseHandle(m_completionPort);
}

unsigned short TcpServer::getBindPort() const { return m_bindPort; }

void TcpServer::onConnectionClosed(TcpClient *) {}

// a pooled operation of kind 1, a 0x40 byte AcceptEx buffer and a fresh accepted-flavour client whose socket AcceptEx connects
void TcpServer::postAccept()
{
    Operation *const op = acquireOperation();
    op->acceptBuffer = ::operator new(0x40);
    op->kind = OK_accept;
    op->server = this;
    TcpClient *const client = new TcpClient(m_completionPort, TcpClient::Accepted());
    op->client = client;
    AcceptEx(static_cast<SOCKET>(m_socket), static_cast<SOCKET>(client->m_socket), op->acceptBuffer, 0, 0x20, 0x20, &op->transferred, &op->overlapped);
}

// the server's port also carries the completions of every accepted client: a finished accept makes the client connected, hands it to the service
// (which creates its Connection, taking its own reference) and posts the next accept; finished sends and received bytes continue the loop as for a client
void TcpServer::update()
{
    for (;;)
    {
        DWORD bytes = 0;
        ULONG_PTR key = 0;
        LPOVERLAPPED overlapped = 0;
        if (!GetQueuedCompletionStatus(m_completionPort, &bytes, &key, &overlapped, 0) || !overlapped)
            return;
        Operation *const op = reinterpret_cast<Operation *>(overlapped);
        bool again = false;
        if (op->kind == OK_accept)
        {
            if (op->server == this && op->acceptBuffer)
            {
                ::operator delete(op->acceptBuffer);
                TcpClient *const client = op->client;
                client->addRef();
                client->onConnected();
                again = true;
                postAccept();
                if (m_service)
                    m_service->onConnectionOpened(client);
                client->release();
            }
        }
        else if (op->kind == OK_send)
            again = true;
        else if (op->kind == OK_receive)
        {
            if (op->client && s_clients.find(op->client) != s_clients.end() && bytes != 0)
                op->client->onData(reinterpret_cast<const unsigned char *>(op->receiveBuffer.data()), bytes);
            // sets the continue flag for a receive whether or not bytes arrived and hands even a zero byte receive to onData, which posts the next receive
            // against a peer that closed gracefully that spins forever, so a zero byte receive is dropped here (the client side, tests the byte count as well)
            again = true;
        }
        releaseOperation(op);
        if (!again)
            return;
    }
}
