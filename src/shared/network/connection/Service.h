// Service.h -- a listening endpoint: owns a UdpManagerMT (or TcpServer), allocates a Connection for every incoming connection.
//
#ifndef SWG_NETWORK_CONNECTION_SERVICE_H
#define SWG_NETWORK_CONNECTION_SERVICE_H

#include "NetworkHandler.h"

#include <set>

class Connection;
class NetworkSetupData;
class TcpClient;
class TcpServer;
class UdpConnectionMT;

namespace Archive
{
    class ByteStream;
}

namespace MessageDispatch
{
    class Callback;
}

struct ConnectionAllocatorBase
{
    virtual ~ConnectionAllocatorBase() = 0;
    virtual ConnectionAllocatorBase *clone() const = 0;
    virtual Connection *allocateConnection(UdpConnectionMT *, TcpClient *t = 0) const = 0;
};

template <typename ConnectionType>
struct ConnectionAllocator : public ConnectionAllocatorBase
{
    ConnectionAllocatorBase *clone() const { return new ConnectionAllocator<ConnectionType>; }

    Connection *allocateConnection(UdpConnectionMT *u, TcpClient *t = 0) const { return new ConnectionType(u, t); }
};

class Service : public NetworkHandler
{
public:
    Service(const ConnectionAllocatorBase &connectionAllocator, const NetworkSetupData &setupData);
    virtual ~Service();

    void onConnectionOpened(TcpClient *accepted);
    void onConnectionOpened(Connection *opened);
    virtual void onConnectionOpened(UdpConnectionMT *udpConnection);
    virtual void onConnectionClosed(Connection *connection);
    void logBackloggedPackets();

    template <typename ConnectionType>
    void setConnectionAllocator(const ConnectionType *const)
    {
        connectionAllocator = new ConnectionAllocator<ConnectionType>();
    }

    int flushAndConfirmAllData();
    void removeConnection(Connection *c);
    void updateTcp();
    void broadcast(Archive::ByteStream const &message, bool reliable);

    // test access
    int getConnectionCountForTesting() const { return static_cast<int>(connections.size()); }

private:
    Service &operator=(const Service &rhs);
    Service(const Service &source);

    const ConnectionAllocatorBase *connectionAllocator;     // +0x1C
    std::set<Connection *> connections;                     // +0x20
    int m_maxConnections;                                   // +0x2C
    MessageDispatch::Callback *m_callback;                  // +0x30
    TcpServer *m_tcpServer;                                 // +0x34
};

#endif
