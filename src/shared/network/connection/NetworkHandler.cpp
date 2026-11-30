// NetworkHandler.cpp -- the shared base of Connection and Service and the process-wide network pump (see NetworkHandler.h).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>

#include "NetworkHandler.h"

#include "Address.h"
#include "ByteStream.h"
#include "Clock.h"
#include "ConfigSharedNetwork.h"
#include "Connection.h"
#include "Fatal.h"
#include "LogicalPacket.h"
#include "ManagerHandler.h"
#include "NetworkSupport.h"
#include "Service.h"
#include "TcpClient.h"
#include "UdpLibraryMT.h"
#include "Watcher.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <deque>
#include <map>
#include <set>
#include <vector>

using SharedNetworkSupport::Guard;
using SharedNetworkSupport::LazyConfigValue;

namespace
{
    // one received message waiting for dispatch (0x20-byte deque element: a watcher of the connection, then the bytes)
    struct QueuedMessage
    {
        QueuedMessage(Connection *target, const unsigned char *bytes, int count)
            : connection(target), data(bytes, static_cast<std::size_t>(count))
        {
        }
        Watcher<Connection> connection;
        Archive::ByteStream data;
    };

    // process-wide state
    struct Pump
    {
        std::set<UdpManagerMT *> managers;
        std::vector<UdpManagerMT *> managersToRelease;  // released after the update that dropped them
        std::deque<QueuedMessage> received;
        std::vector<Service *> services;
        std::vector<Connection *> disconnects;
        std::map<std::string, std::pair<int, int>> messageCounts;   // name -> (count, bytes)
        int bytesSent = 0;
        int bytesReceived = 0;
        int packetsSent = 0;
        int packetsReceived = 0;
        bool updating = false;
        bool removing = false;
        uint64_t frame = 0;
    };
    Pump g_pump;

    bool g_logDispatchThrottle = false;   // debug flag networkHandlerDispatchLogThrottle
    bool g_logBacklogs = true;            // 1 in the original, debug flag logBackloggedPackets

    // the original registers this flag from a static initialiser, not from install
    const bool g_backlogFlagRegistered = (SharedNetworkSupport::registerDebugFlag(&g_logBacklogs, "SharedNetwork", "logBackloggedPackets"), true);

    // configuration values the original caches on first use (function-local statics)
    LazyConfigValue<int> g_packetSizeWarning(ConfigSharedNetwork::getPacketSizeWarnThreshold);
    LazyConfigValue<bool> g_logTraffic(ConfigSharedNetwork::getLogAllNetworkTraffic);
    LazyConfigValue<bool> g_countMessages(ConfigSharedNetwork::getReportMessages);
    LazyConfigValue<int> g_backlogThreshold(ConfigSharedNetwork::getLogBackloggedPacketThreshold);
    LazyConfigValue<int> g_packetCountWarning(ConfigSharedNetwork::getPacketCountWarnThreshold);
    LazyConfigValue<int> g_byteCountWarning(ConfigSharedNetwork::getByteCountWarnThreshold);
    LazyConfigValue<bool> g_flushAndConfirm(ConfigSharedNetwork::getEnableFlushAndConfirmAllData);

    // the traffic log: letters as they are, every other byte as "[n]"
    std::string describeBytes(const unsigned char *bytes, int count)
    {
        std::string text;
        for (int index = 0; index < count; ++index)
        {
            const unsigned char value = bytes[index];
            if (std::isalpha(value))
            {
                text += static_cast<char>(value);
                continue;
            }
            char number[16];
            _snprintf(number, sizeof(number), "[%d]", value);
            text += number;
        }
        return text;
    }

    void dropManager(UdpManagerMT *manager)
    {
        g_pump.managers.erase(manager);
        if (manager != nullptr)
            manager->Release();
    }

    // the clearBytesThisFrame warnings: true when the count is above a positive threshold
    bool over(int threshold, int count)
    {
        return threshold > 0 && threshold < count;
    }
}

NetworkHandler::NetworkHandler() : m_bindPort(0), m_bindAddress(""), m_udpManager(nullptr), m_managerHandler(nullptr)
{
    m_managerHandler = new ManagerHandler(this);
}

// a manager dropped while update walks the managers is released after that walk
NetworkHandler::~NetworkHandler()
{
    if (m_udpManager != nullptr)
        m_udpManager->ClearHandler();
    m_managerHandler->setOwner(nullptr);
    m_managerHandler->Release();
    m_managerHandler = nullptr;

    if (m_udpManager == nullptr)
        return;
    if (g_pump.updating)
    {
        g_pump.managersToRelease.push_back(m_udpManager);
        return;
    }
    dropManager(m_udpManager);
    m_udpManager = nullptr;
}

// hands the queued messages to their connections.  With the dispatch throttle on, a backlog no larger than the
// configured queue size is only worked on for the configured number of milliseconds per call.
void NetworkHandler::dispatch()
{
    SharedNetworkSupport::logManagerUpdate();   // LogManager::update
    UdpLibraryMT::mainThreadUpdate();

    std::deque<QueuedMessage> &queue = g_pump.received;
    if (queue.empty())
        return;

    const std::size_t sizeAtStart = queue.size();
    const uint32_t start = static_cast<uint32_t>(Clock::timeMs());
    const bool throttled = ConfigSharedNetwork::getNetworkHandlerDispatchThrottle();
    const unsigned budgetMs = static_cast<unsigned>(ConfigSharedNetwork::getNetworkHandlerDispatchThrottleTimeMilliseconds());
    const unsigned backlogLimit = static_cast<unsigned>(ConfigSharedNetwork::getNetworkHandlerDispatchQueueSize());

    const auto mayContinue = [&]() {
        if (queue.empty())
            return false;
        if (queue.size() > backlogLimit || !throttled)
            return true;
        return static_cast<uint32_t>(Clock::timeMs()) - start < budgetMs;
    };

    while (mayContinue())
    {
        QueuedMessage &message = queue.front();
        if (Connection *const target = message.connection.getPointer())
        {
            try
            {
                const int size = static_cast<int>(message.data.getSize());
                reportBytesReceived(size);
                const int warnAbove = g_packetSizeWarning.get();
                if (warnAbove > 0 && size > warnAbove)
                    Warning("large packet received (%d bytes) exceeds warning threshold %d defined as SharedNetwork/packetSizeWarnThreshold", size, warnAbove);
                target->receive(message.data);
            }
            catch (const Archive::ReadException &problem)
            {
                Warning("Unhandled Archive read error (%s) on connection. Continuing to throw from NetwokrHandler::Dispatch", problem.what());
                throw;
            }
        }
        queue.pop_front();
    }

    if (g_logDispatchThrottle && throttled && !queue.empty())
        FoundationDebug::reportf(FoundationDebug::RF_log, "NetworkHandler::dispatch: services.inputQueue has %d/%d messages remaining\n",
                                 static_cast<int>(queue.size()), static_cast<int>(sizeAtStart));
}

// with flush-and-confirm enabled every service flushes (vtable slot 3), otherwise one ordinary update
void NetworkHandler::flushAndConfirmAll()
{
    if (!g_flushAndConfirm.get())
    {
        update();
        return;
    }
    for (Service *const service : g_pump.services)
        service->flushAndConfirmAllData();
}

void NetworkHandler::newManager(UdpManagerMT *manager)
{
    g_pump.managers.insert(manager);
}

void NetworkHandler::newService(Service *service)
{
    g_pump.services.push_back(service);
}

void NetworkHandler::removeService(Service *service)
{
    std::vector<Service *> &services = g_pump.services;
    const std::vector<Service *>::iterator found = std::find(services.begin(), services.end(), service);
    if (found != services.end())
        services.erase(found);
}

void NetworkHandler::onConnect(void *owner, UdpConnectionMT *opened)
{
    if (owner != nullptr && opened != nullptr)
        static_cast<NetworkHandler *>(owner)->onConnectionOpened(opened);
}

// queues the bytes for dispatch; with logAllNetworkTraffic they are also logged (not for the network-log connection)
void NetworkHandler::onReceive(Connection *target, const unsigned char *bytes, int count)
{
    if (target == nullptr)
        return;
    g_pump.received.emplace_back(target, bytes, count);

    if (!g_logTraffic.get() || target->isNetLogConnection())
        return;
    char port[7] = {};
    _snprintf(port, sizeof(port), "%d", target->getRemotePort());
    const std::string channel = "Network:Recv:" + target->getRemoteAddress() + ":" + port;
    SharedNetworkSupport::logf(channel, "%s", describeBytes(bytes, count).c_str());
}

void NetworkHandler::onReceive(void *, UdpConnectionMT *from, const unsigned char *bytes, int count)
{
    onReceive(static_cast<Connection *>(from->GetPassThroughData()), bytes, count);
}

void NetworkHandler::onTerminate(Connection *ended)
{
    if (ended == nullptr)
        return;
    ended->setDisconnectReason("NetworkHandler::onTerminate called");
    ended->disconnect();
}

// the UDP connection is kept alive while its Connection is told, then detached from it
void NetworkHandler::onTerminate(void *owner, UdpConnectionMT *ended)
{
    if (owner == nullptr || ended == nullptr)
        return;
    ended->AddRef();
    onTerminate(static_cast<Connection *>(ended->GetPassThroughData()));
    ended->SetPassThroughData(nullptr);
    ended->Release();
}

void NetworkHandler::setBindAddress(const std::string &where)
{
    m_bindAddress = where;
}

void NetworkHandler::setBindPort(unsigned short port)
{
    m_bindPort = port;
}

void NetworkHandler::install()
{
    Connection::install();
    UdpLibraryMT::install();
    SharedNetworkSupport::registerDebugFlag(&g_logDispatchThrottle, "SharedNetwork", "networkHandlerDispatchLogThrottle");
}

// deleting a service takes it out of the list (its destructor calls removeService)
void NetworkHandler::remove()
{
    g_pump.removing = true;
    while (!g_pump.services.empty())
        delete g_pump.services.front();
    UdpLibraryMT::remove();
    Connection::remove();
    SharedNetworkSupport::unregisterDebugFlag(&g_logDispatchThrottle);
}

// without the network thread the managers and TCP servers get their time here; then (under the network mutex) the
// connections that asked to disconnect are closed and deleted
void NetworkHandler::update()
{
    if (!UdpLibraryMT::getUseNetworkThread())
    {
        g_pump.updating = true;
        for (UdpManagerMT *const manager : g_pump.managers)
            manager->GiveTime();
        for (Service *const service : g_pump.services)
            service->updateTcp();
        Connection::update();
        TcpClient::flushPendingWrites();
        g_pump.updating = false;

        for (UdpManagerMT *const manager : g_pump.managersToRelease)
            dropManager(manager);
        g_pump.managersToRelease.clear();
    }

    Guard lock(UdpLibraryMT::getMutex());
    std::vector<Connection *> &pending = g_pump.disconnects;
    while (!pending.empty())
    {
        Connection *const closing = pending.front();
        pending.erase(pending.begin());
        closing->onConnectionClosed();
        delete closing;
    }
}

int NetworkHandler::getBytesReceivedThisFrame()
{
    return g_pump.bytesReceived;
}

int NetworkHandler::getBytesSentThisFrame()
{
    return g_pump.bytesSent;
}

void NetworkHandler::reportBytesReceived(int count)
{
    g_pump.bytesReceived += count;
    g_pump.packetsReceived += 1;
}

void NetworkHandler::reportBytesSent(int count)
{
    g_pump.bytesSent += count;
    g_pump.packetsSent += 1;
}

int NetworkHandler::getPacketsReceivedThisFrame()
{
    return g_pump.packetsReceived;
}

int NetworkHandler::getPacketsSentThisFrame()
{
    return g_pump.packetsSent;
}

// per message name, how often and how many bytes this frame (only with reportMessages)
void NetworkHandler::reportMessage(const std::string &kind, int byteCount)
{
    if (!g_countMessages.get())
        return;
    std::pair<int, int> &tally = g_pump.messageCounts[kind];
    ++tally.first;
    tally.second += byteCount;
}

// end-of-frame statistics: backlog report, excessive packet / byte warnings (then the message counts), reset
void NetworkHandler::clearBytesThisFrame()
{
    ++g_pump.frame;
    Guard lock(UdpLibraryMT::getMutex());

    // the threshold is read (and cached) whether or not the debug flag is set, as does
    const int backlogThreshold = g_backlogThreshold.get();
    if (g_logBacklogs && backlogThreshold > 0)
        for (Service *const service : g_pump.services)
            service->logBackloggedPackets();

    bool excessive = false;
    const int packetLimit = g_packetCountWarning.get();
    if (over(packetLimit, g_pump.packetsSent))
    {
        SharedNetworkSupport::logf("Network:ExcessivePackets:Send",
                                   "packet send count (%d packets) for this frame exceeds warning threshold %d defined as SharedNetwork/packetCountWarnThreshold",
                                   getPacketsSentThisFrame(), packetLimit);
        excessive = true;
    }
    if (over(packetLimit, g_pump.packetsReceived))
    {
        SharedNetworkSupport::logf("Network:ExcessivePackets:Recv",
                                   "packet receive count (%d packets) for this frame exceeds warning threshold %d defined as SharedNetwork/packetCountWarnThreshold",
                                   g_pump.packetsReceived, packetLimit);
        excessive = true;
    }
    const int byteLimit = g_byteCountWarning.get();
    if (over(byteLimit, g_pump.bytesSent))
    {
        SharedNetworkSupport::logf("Network:ExcessiveBytes:Send",
                                   "byte send count (%d bytes) for this frame exceeds warning threshold %d defined as SharedNetwork/byteCountWarnThreshold",
                                   g_pump.bytesSent, byteLimit);
        excessive = true;
    }
    if (over(byteLimit, g_pump.bytesReceived))
    {
        SharedNetworkSupport::logf("Network:ExcessiveBytes:Recv",
                                   "byte receive count (%d bytes) for this frame exceeds warning threshold %d defined as SharedNetwork/byteCountWarnThreshold",
                                   g_pump.bytesReceived, byteLimit);
        excessive = true;
    }

    if (excessive && g_countMessages.get())
    {
        static char line[256];
        for (const std::map<std::string, std::pair<int, int>>::value_type &entry : g_pump.messageCounts)
        {
            _snprintf(line, sizeof(line), "[%s] - %d messages, %d total bytes", entry.first.c_str(), entry.second.first, entry.second.second);
            SharedNetworkSupport::logf("Network:MessageCount", "%s", line);
        }
    }

    g_pump.messageCounts.clear();
    g_pump.bytesReceived = 0;
    g_pump.bytesSent = 0;
    g_pump.packetsReceived = 0;
    g_pump.packetsSent = 0;
}

// from this handler's manager, or a free-standing packet without one
LogicalPacket const *NetworkHandler::createPacket(unsigned char const *bytes, int count)
{
    return m_udpManager != nullptr ? m_udpManager->CreatePacket(bytes, count) : UdpMiscMT::CreateQuickLogicalPacket(bytes, count);
}

void NetworkHandler::releasePacket(LogicalPacket const *done)
{
    done->Release();
}

bool NetworkHandler::removing()
{
    return g_pump.removing;
}

bool NetworkHandler::isPortReserved(unsigned short port)
{
    return ConfigSharedNetwork::getIsPortReserved(port);
}

// queued once for the next update (nothing is queued while the network shuts down)
void NetworkHandler::disconnectConnection(Connection *closing)
{
    if (g_pump.removing)
        return;
    std::vector<Connection *> &pending = g_pump.disconnects;
    if (std::find(pending.begin(), pending.end(), closing) == pending.end())
        pending.push_back(closing);
}

uint64_t NetworkHandler::getCurrentFrame()
{
    return g_pump.frame;
}

// the ManagerHandler totals
int NetworkHandler::getRecvTotalCompressedByteCount()
{
    return ManagerHandler::getRecvTotalCompressedByteCount();
}

int NetworkHandler::getRecvTotalUncompressedByteCount()
{
    return ManagerHandler::getRecvTotalUncompressedByteCount();
}

int NetworkHandler::getSendTotalCompressedByteCount()
{
    return ManagerHandler::getSendTotalCompressedByteCount();
}

int NetworkHandler::getSendTotalUncompressedByteCount()
{
    return ManagerHandler::getSendTotalUncompressedByteCount();
}

double NetworkHandler::getTotalCompressionRatio()
{
    return ManagerHandler::getTotalCompressionRatio();
}

// whether the address resolves to one of this host's interface addresses
bool NetworkHandler::isAddressLocal(const std::string &hostOrAddress)
{
    Address resolved(hostOrAddress, 0);
    for (const std::pair<std::string, std::string> &entry : getInterfaceAddresses())
        if (entry.second == resolved.getHostAddress())
            return true;
    return false;
}

// the host's own address, resolved once from gethostname
const std::string &NetworkHandler::getHostName()
{
    static const std::string s_hostAddress = []() {
        char name[512] = {};
        if (gethostname(name, sizeof(name)) != 0)
            return std::string();
        return Address(name, 0).getHostAddress();
    }();
    return s_hostAddress;
}

// always empty in this build
const std::vector<std::pair<std::string, std::string>> &NetworkHandler::getInterfaceAddresses()
{
    static const std::vector<std::pair<std::string, std::string>> s_none;
    return s_none;
}

// ----------------------------------------------------------------------
// test seams (not in the original)

void NetworkHandler::resetForTesting()
{
    g_pump.received.clear();
    g_pump.managersToRelease.clear();
    g_pump.managers.clear();
    g_pump.services.clear();
    g_pump.disconnects.clear();
    g_pump.messageCounts.clear();
    g_pump.bytesSent = 0;
    g_pump.bytesReceived = 0;
    g_pump.packetsSent = 0;
    g_pump.packetsReceived = 0;
    g_pump.updating = false;
    g_pump.removing = false;
    g_pump.frame = 0;
    SharedNetworkSupport::LazyConfigValueBase::resetAll();
}

int NetworkHandler::getInputQueueSizeForTesting()
{
    return static_cast<int>(g_pump.received.size());
}

int NetworkHandler::getDeferredDisconnectCountForTesting()
{
    return static_cast<int>(g_pump.disconnects.size());
}

int NetworkHandler::getServiceCountForTesting()
{
    return static_cast<int>(g_pump.services.size());
}

int NetworkHandler::getUdpManagerCountForTesting()
{
    return static_cast<int>(g_pump.managers.size());
}

std::vector<std::pair<std::string, std::pair<int, int>>> NetworkHandler::getMessageCountsForTesting()
{
    return std::vector<std::pair<std::string, std::pair<int, int>>>(g_pump.messageCounts.begin(), g_pump.messageCounts.end());
}
