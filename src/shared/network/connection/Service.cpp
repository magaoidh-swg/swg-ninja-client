// Service.cpp -- a listening endpoint that turns every accepted UDP / TCP connection into a Connection; the layout is in Service.h.
#include "Service.h"

#include "ByteStream.h"
#include "Clock.h"
#include "ConfigSharedNetwork.h"
#include "Connection.h"
#include "Fatal.h"
#include "ManagerHandler.h"
#include "NetworkSetupData.h"
#include "NetworkSupport.h"
#include "TcpClient.h"
#include "Transceiver.h"
#include "UdpLibraryMT.h"

#include <algorithm>
#include <cstring>

namespace
{
    SharedNetworkSupport::LazyConfigValue<int> g_backlogThreshold(ConfigSharedNetwork::getLogBackloggedPacketThreshold);

    using InterfaceList = std::vector<std::pair<std::string, std::string>>;

    // The bind interface may name an interface or one of the host's addresses; failing that, the first address it is a proper
    // prefix of is taken.  An empty result binds to every interface.
    std::string addressForInterface(const std::string &wanted)
    {
        if (wanted.empty())
            return std::string();

        const InterfaceList &interfaces = NetworkHandler::getInterfaceAddresses();
        for (const InterfaceList::value_type &entry : interfaces)
            if (entry.first == wanted || entry.second == wanted)
                return entry.second;

        for (const InterfaceList::value_type &entry : interfaces)
            if (wanted.size() < entry.second.size() && entry.second.compare(0, wanted.size(), wanted) == 0)
                return entry.second;
        return std::string();
    }

    // the UdpManagerMT settings of a listening service
    void fillServiceParams(UdpManagerMT::Params &params, const NetworkSetupData &setup, UdpManagerHandlerInternal *handler, const std::string &bindTo)
    {
        params.handler = handler;
        params.crcBytes = setup.crcBytes;
        params.hashTableSize = setup.hashTableSize;
        params.incomingBufferSize = setup.incomingBufferSize;
        params.outgoingBufferSize = setup.outgoingBufferSize;
        params.clockSyncDelay = 0;   // a service does not sync its clock to its clients
        params.keepAliveDelay = setup.keepAliveDelay;
        params.maxConnections = setup.maxConnections;
        params.maxRawPacketSize = setup.maxRawPacketSize;
        params.maxDataHoldTime = setup.maxDataHoldTime;
        params.packetHistoryMax = setup.packetHistoryMax;
        params.port = setup.port;
        params.pooledPacketMax = setup.pooledPacketMax;
        params.pooledPacketSize = setup.pooledPacketSize;
        params.pooledPacketInitial = setup.pooledPacketInitial;
        params.oldestUnacknowledgedTimeout = setup.oldestUnacknowledgedTimeout;
        params.processIcmpErrors = setup.processIcmpErrors;
        params.noDataTimeout = setup.noDataTimeout;
        params.reliableOverflowBytes = setup.reliableOverflowBytes;
        params.icmpErrorRetryPeriod = setup.icmpErrorRetryPeriod;
        params.maxDataHoldSize = setup.maxDataHoldSize;
        params.allowPortRemapping = setup.allowPortRemapping;
        params.allowIncomingConnections = true;   // the repository's UdpManager only accepts connections when asked to
        if (!bindTo.empty())
            std::strncpy(params.bindIpAddress, bindTo.c_str(), sizeof(params.bindIpAddress) - 1);

        params.reliable[0].maxInstandingPackets = setup.maxInstandingPackets;
        params.reliable[0].maxOutstandingBytes = setup.maxOutstandingBytes;
        params.reliable[0].maxOutstandingPackets = setup.maxOutstandingPackets;
        params.reliable[0].processOnSend = setup.processOnSend;
        params.reliable[0].congestionWindowMinimum = setup.congestionWindowMinimum;
        params.reliable[0].resendDelayAdjust = setup.resendDelayAdjust;
        params.reliable[0].resendDelayPercent = setup.resendDelayPercent;
        std::fill(params.reliable + 1, params.reliable + 4, params.reliable[0]);

        params.userSuppliedEncryptExpansionBytes = 1;
        if (setup.compress)
        {
            params.encryptMethod[0] = cEncryptMethodUserSupplied;
            params.encryptMethod[1] = cEncryptMethodXor;
        }
    }
}

ConnectionAllocatorBase::~ConnectionAllocatorBase()
{
}

Service::Service(const ConnectionAllocatorBase &allocator, const NetworkSetupData &settings)
    : NetworkHandler(), connectionAllocator(allocator.clone()), connections(), m_maxConnections(0), m_callback(new MessageDispatch::Callback),
      m_tcpServer(nullptr)
{
    const std::string bindTo = addressForInterface(settings.bindInterface);

    if (settings.useTcp)
    {
        m_tcpServer = new TcpServer(this, bindTo, settings.port);
        setBindPort(m_tcpServer->getBindPort());
    }
    else
    {
        UdpManagerMT::Params params;
        fillServiceParams(params, settings, m_managerHandler != nullptr ? m_managerHandler->getManagerHandler() : nullptr, bindTo);

        if (settings.port != 0)
        {
            m_udpManager = new UdpManagerMT(&params);
            setBindPort(static_cast<unsigned short>(m_udpManager->GetLocalPort()));
        }
        else
        {
            // any free port that is not reserved; the replacement manager is created before the rejected one is released
            m_udpManager = nullptr;
            UdpManagerMT *candidate = nullptr;
            while (m_udpManager == nullptr)
            {
                if (candidate == nullptr)
                    candidate = new UdpManagerMT(&params);
                m_udpManager = candidate;
                setBindPort(static_cast<unsigned short>(m_udpManager->GetLocalPort()));
                if (!isPortReserved(getBindPort()))
                    break;
                candidate = new UdpManagerMT(&params);
                m_udpManager->Release();
                m_udpManager = nullptr;
            }
        }
        newManager(m_udpManager);
    }

    setBindAddress(bindTo.empty() ? NetworkHandler::getHostName() : bindTo);
    m_maxConnections = settings.maxConnections;
    newService(this);

    // closed connections are reported on the process-wide Transceiver<Connection *>
    m_callback->connect(*this, &Service::onConnectionClosed);
}

// the remaining connections lose their service and are disconnected
Service::~Service()
{
    removeService(this);

    for (Connection *const connection : connections)
    {
        connection->setDisconnectReason("Service destroyed");
        connection->setService(nullptr);
        connection->disconnect();
    }

    delete connectionAllocator;
    delete m_callback;
    connections.clear();
    connectionAllocator = nullptr;
    m_callback = nullptr;
    delete m_tcpServer;
}

void Service::onConnectionClosed(Connection *closed)
{
    if (closed == nullptr)
        return;
    const std::set<Connection *>::iterator found = connections.find(closed);
    if (found != connections.end())
    {
        if (m_tcpServer != nullptr)
            m_tcpServer->onConnectionClosed(closed->getTcpClient());
        connections.erase(found);
    }
    closed->setService(nullptr);
}

void Service::onConnectionOpened(Connection *opened)
{
    if (opened == nullptr)
        return;
    opened->setService(this);
    opened->onConnectionOpened();
    connections.insert(opened);
    if (connections.size() >= static_cast<std::size_t>(m_maxConnections))
        Warning("Service has reached it's maximum connection count %d", m_maxConnections);
}

void Service::onConnectionOpened(UdpConnectionMT *accepted)
{
    onConnectionOpened(connectionAllocator->allocateConnection(accepted));
}

void Service::onConnectionOpened(TcpClient *accepted)
{
    onConnectionOpened(connectionAllocator->allocateConnection(nullptr, accepted));
}

void Service::removeConnection(Connection *gone)
{
    connections.erase(gone);
    gone->setService(nullptr);
}

// pumps the manager until no connection has bytes pending; every stallReportDelay milliseconds the connections that still
// wait are told how long they have been stalled
int Service::flushAndConfirmAllData()
{
    if (m_udpManager == nullptr)
        return 0;

    const unsigned long started = static_cast<unsigned long>(Clock::timeMs());
    unsigned long nextReport = static_cast<unsigned long>(ConfigSharedNetwork::getStallReportDelay());
    int pending = 0;
    do
    {
        const bool report = nextReport > 0 && static_cast<unsigned long>(Clock::timeMs()) - nextReport > started;

        m_udpManager->GiveTime();
        pending = 0;
        for (Connection *const connection : connections)
        {
            const int waiting = connection->udpConnection->TotalPendingBytes();
            if (report && waiting > 0)
                connection->onConnectionStalled(static_cast<unsigned long>(Clock::timeMs()) - started);
            pending += connection->udpConnection->TotalPendingBytes();
        }

        if (report)
            nextReport += static_cast<unsigned long>(ConfigSharedNetwork::getStallReportDelay());
    } while (pending > 0);
    return 0;
}

// connections with more pending bytes than logBackloggedPacketThreshold
void Service::logBackloggedPackets()
{
    const int threshold = g_backlogThreshold.get();
    for (Connection *const connection : connections)
    {
        const int pending = connection->getPendingBytes();
        if (pending <= threshold)
            continue;
        SharedNetworkSupport::logf("Network",
                                   "Backlog:%s:%s [%d] bytes still pending, congestion window size=%d. ack average ping=%d, oldest unacknowledged=%d, lastSend=%d, lastReceive=%d",
                                   connection->getRemoteAddress().c_str(), connection->getConnectionDescription().c_str(), pending,
                                   connection->getCongestionWindowSize(), connection->getAckAveragePing(), connection->getOldestUnacknowledgedAge(),
                                   connection->getLastSend(), connection->getLastReceive());
    }
}

void Service::updateTcp()
{
    if (m_tcpServer != nullptr)
        m_tcpServer->update();
}

void Service::broadcast(Archive::ByteStream const &message, bool reliable)
{
    for (Connection *const connection : connections)
        connection->send(message, reliable);
}
