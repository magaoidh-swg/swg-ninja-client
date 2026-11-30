// Connection.cpp -- one network connection (UDP, or TCP with useTcp) with deferred sends, traffic statistics and overflow control;
// the layout and the virtual slots are in Connection.h.
#include "Connection.h"

#include "ByteStream.h"
#include "Clock.h"
#include "ConfigSharedNetwork.h"
#include "ConnectionHandler.h"
#include "DeferredSend.h"
#include "Fatal.h"
#include "LogicalPacket.h"
#include "ManagerHandler.h"
#include "NetworkSetupData.h"
#include "NetworkSupport.h"
#include "Os.h"
#include "Service.h"
#include "TcpClient.h"
#include "Transceiver.h"
#include "UdpConnectionMT.h"
#include "UdpLibraryMT.h"
#include "UdpManagerMT.h"

#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>

using SharedNetworkSupport::LazyConfigValue;
using SharedNetworkSupport::logf;

namespace
{
    std::vector<Connection *> g_all;       // every connection
    std::vector<Connection *> g_tcpOut;    // outgoing TCP connections (updated by Connection::update)

    // configuration the original caches on first use
    LazyConfigValue<int> g_statsInterval(ConfigSharedNetwork::getReportStatisticsInterval);
    LazyConfigValue<bool> g_countMessages(ConfigSharedNetwork::getReportMessages);
    LazyConfigValue<bool> g_logTraffic(ConfigSharedNetwork::getLogAllNetworkTraffic);
    LazyConfigValue<int> g_packetSizeWarning(ConfigSharedNetwork::getPacketSizeWarnThreshold);

    // the frame start time in milliseconds (low 32 bits)
    unsigned long frameMs()
    {
        return static_cast<unsigned long>(Clock::lastFrameTimeMs());
    }

    void forget(std::vector<Connection *> &list, Connection *connection)
    {
        const std::vector<Connection *>::iterator found = std::find(list.begin(), list.end(), connection);
        if (found != list.end())
            list.erase(found);
    }

    // "<prefix><address>:<port>"
    std::string channelFor(const char *prefix, const std::string &address, unsigned short port)
    {
        char portText[7] = {};
        _snprintf(portText, sizeof(portText), "%d", port);
        return prefix + address + ":" + portText;
    }

    // the traffic log: letters as they are, every other byte as "[n]"
    std::string describeBytes(const unsigned char *bytes, std::size_t count)
    {
        std::string text;
        for (std::size_t index = 0; index < count; ++index)
        {
            const unsigned char value = bytes[index];
            if (std::isalpha(value))
                text += static_cast<char>(value);
            else
            {
                char number[16];
                _snprintf(number, sizeof(number), "[%d]", value);
                text += number;
            }
        }
        return text;
    }

    // "constructor", "destructor", "onConnectionOpened()", "onConnectionClosed()" lines of the "Connection" channel
    void logLifecycle(const char *event, const std::string &address, unsigned short port, const std::string &description)
    {
        logf("Connection", "%s %s(%d) [%s:%d %s]", event, Os::getProgramName(), static_cast<int>(Os::getProcessId()), address.c_str(),
             static_cast<int>(port), description.c_str());
    }

    // The per-direction traffic statistics of receive and reportSend: once per report interval the current
    // average and peak rates are logged on "Network:ConnectionStats<Recv|Send>:<address>:<port>".
    struct RateReport
    {
        int &total;
        unsigned long &sinceReport;
        unsigned long &lastTime;
        unsigned long &lastReport;
        int &peak;
        int &average;
    };

    // returns the log channel when a report was written (for the compression line), an empty string otherwise
    std::string updateRates(RateReport rates, int bytes, unsigned long started, int interval, const char *prefix, const std::string &address,
                            unsigned short port)
    {
        rates.total += bytes;
        rates.sinceReport += static_cast<unsigned long>(bytes);
        rates.lastTime = frameMs();
        if (!(rates.lastReport + static_cast<unsigned long>(interval) < rates.lastTime))
            return std::string();

        const unsigned long lifeSeconds = (rates.lastTime - started) / 1000;
        if (lifeSeconds == 0)
            return std::string();
        const unsigned long reportSeconds = (rates.lastTime - rates.lastReport) / 1000;
        if (reportSeconds == 0)
            return std::string();

        const int current = static_cast<int>(rates.sinceReport / reportSeconds);
        if (current > rates.peak)
            rates.peak = current;
        rates.average = static_cast<int>(static_cast<unsigned int>(rates.total) / lifeSeconds);

        std::string channel = channelFor(prefix, address, port);
        logf(channel, "Current(%d/sec), Average(%d/sec), Peak(%d/sec) Total Bytes(%d) Total Time(%lu)", current, rates.average, rates.peak, rates.total,
             lifeSeconds);
        rates.lastReport = rates.lastTime;
        rates.sinceReport = 0;
        return channel;
    }

    // the UdpManagerMT settings of an outgoing connection (one connection, hash table of one)
    void fillClientParams(UdpManagerMT::Params &params, const NetworkSetupData &setup, UdpManagerHandlerInternal *handler)
    {
        params.handler = handler;
        params.crcBytes = setup.crcBytes;
        params.hashTableSize = 1;
        params.incomingBufferSize = setup.incomingBufferSize;
        params.outgoingBufferSize = setup.outgoingBufferSize;
        params.clockSyncDelay = setup.clockSyncDelay;
        params.keepAliveDelay = setup.keepAliveDelay;
        params.maxConnections = 1;
        params.maxRawPacketSize = setup.maxRawPacketSize;
        params.maxDataHoldSize = setup.maxDataHoldSize;
        params.pooledPacketMax = setup.pooledPacketMax;
        params.pooledPacketSize = setup.pooledPacketSize;
        params.oldestUnacknowledgedTimeout = setup.oldestUnacknowledgedTimeout;
        params.processIcmpErrors = setup.processIcmpErrors;
        params.noDataTimeout = setup.noDataTimeout;
        params.reliableOverflowBytes = setup.reliableOverflowBytes;
        params.allowPortRemapping = setup.allowPortRemapping;
        params.userSuppliedEncryptExpansionBytes = 1;

        // the same reliable channel configuration on all four channels
        params.reliable[0].maxInstandingPackets = setup.maxInstandingPackets;
        params.reliable[0].maxOutstandingBytes = setup.maxOutstandingBytes;
        params.reliable[0].maxOutstandingPackets = setup.maxOutstandingPackets;
        params.reliable[0].processOnSend = setup.processOnSend;
        params.reliable[0].fragmentSize = setup.fragmentSize;
        params.reliable[0].congestionWindowMinimum = setup.congestionWindowMinimum;
        params.reliable[0].resendDelayAdjust = setup.resendDelayAdjust;
        std::fill(params.reliable + 1, params.reliable + 4, params.reliable[0]);
    }
}

// ======================================================================

// the outgoing connection.  UDP: a private manager on a port that is not reserved, then the connection attempt.  TCP: a
// client on a local port that is neither reserved nor the remote port.  Without an address or port nothing is opened.
Connection::Connection(const std::string &address, const unsigned short port, const NetworkSetupData &settings)
    : NetworkHandler(), udpConnection(nullptr), m_pendingPackets(), m_currentFrame(0), m_remoteAddress(address), m_remotePort(port), m_deferredMessages(),
      m_deferredDataSize(0), m_watchedByList(), m_overflowLimit(ConfigSharedNetwork::getOverflowLimit()), m_bytesReceived(0), m_bytesSent(0),
      m_sendPeakBytesPerSecond(0), m_sendAverageBytesPerSecond(0), m_connectionStartTime(frameMs()), m_recvPeakBytesPerSecond(0),
      m_recvAverageBytesPerSecond(0), m_lastRecvTime(frameMs()), m_lastSendTime(frameMs()), m_lastRecvReportTime(frameMs()),
      m_lastSendReportTime(frameMs()), m_recvBytesReportInterval(0), m_sendBytesReportInterval(0), m_service(nullptr), m_description(),
      m_connectionHandler(nullptr), m_tcpClient(nullptr), m_tcpHeader(nullptr), m_tcpInput(nullptr), m_disconnecting(false), m_disconnectReason()
{
    m_connectionHandler = new ConnectionHandler(this);

    if (!m_remoteAddress.empty() && m_remotePort != 0)
    {
        if (settings.useTcp)
        {
            for (;;)
            {
                TcpClient *const candidate = new TcpClient(address, port);
                candidate->addRef();
                m_tcpClient = candidate;
                setBindPort(candidate->getBindPort());
                if (!isPortReserved(getBindPort()) && getBindPort() != port)
                    break;
                candidate->release();
                m_tcpClient = nullptr;
            }
            m_tcpClient->setConnection(this);
            g_tcpOut.push_back(this);
            m_tcpHeader = new Archive::ByteStream();
            m_tcpInput = new Archive::ByteStream();
        }
        else
        {
            UdpManagerMT::Params params;
            fillClientParams(params, settings, m_managerHandler != nullptr ? m_managerHandler->getManagerHandler() : nullptr);
            for (;;)
            {
                m_udpManager = new UdpManagerMT(&params);
                setBindPort(static_cast<unsigned short>(m_udpManager->GetLocalPort()));
                if (!isPortReserved(getBindPort()))
                    break;
                m_udpManager->Release();
                m_udpManager = nullptr;
            }
            UdpConnectionMT *const attempt = m_udpManager->EstablishConnection(address.c_str(), port);
            udpConnection = attempt;
            if (attempt != nullptr)
            {
                attempt->SetPassThroughData(this);
                attempt->SetHandler(m_connectionHandler);
                newManager(m_udpManager);
            }
        }
    }

    g_all.push_back(this);
}

// a connection a Service accepted (UDP), or one a TcpServer accepted
Connection::Connection(UdpConnectionMT *accepted, TcpClient *tcp)
    : NetworkHandler(), udpConnection(accepted), m_pendingPackets(), m_currentFrame(0), m_remoteAddress(), m_remotePort(0),
      m_deferredMessages(), m_deferredDataSize(0), m_watchedByList(), m_overflowLimit(ConfigSharedNetwork::getOverflowLimit()), m_bytesReceived(0),
      m_bytesSent(0), m_sendPeakBytesPerSecond(0), m_sendAverageBytesPerSecond(0), m_connectionStartTime(frameMs()), m_recvPeakBytesPerSecond(0),
      m_recvAverageBytesPerSecond(0), m_lastRecvTime(frameMs()), m_lastSendTime(frameMs()), m_lastRecvReportTime(frameMs()),
      m_lastSendReportTime(frameMs()), m_recvBytesReportInterval(0), m_sendBytesReportInterval(0), m_service(nullptr), m_description(),
      m_connectionHandler(nullptr), m_tcpClient(tcp), m_tcpHeader(nullptr), m_tcpInput(nullptr), m_disconnecting(false), m_disconnectReason()
{
    if (tcp != nullptr)
    {
        m_tcpHeader = new Archive::ByteStream;
        m_tcpInput = new Archive::ByteStream;
        tcp->addRef();
        tcp->setConnection(this);
        m_remoteAddress = tcp->getRemoteAddress();
        m_remotePort = tcp->getRemotePort();
    }
    else
    {
        // (the original reaches the null check only after using the connection)
        ConnectionHandler *const handler = new ConnectionHandler(this);
        m_connectionHandler = handler;
        accepted->SetHandler(handler);
        accepted->SetPassThroughData(this);
        accepted->AddRef();
        if (accepted != nullptr)
        {
            char dotted[1024] = {};
            accepted->GetDestinationIp().GetAddress(dotted);
            m_remoteAddress = dotted;
            m_remotePort = static_cast<unsigned short>(accepted->GetDestinationPort());
        }
    }

    if (ConfigSharedNetwork::getLogConnectionConstructionDestruction())
        logLifecycle("constructor", m_remoteAddress, m_remotePort, m_description);
    g_all.push_back(this);
}

// deleting form.  Every destroyed connection is announced on the process-wide Transceiver<Connection *>
// the services listen there for their closed connections.
Connection::~Connection()
{
    if (ConfigSharedNetwork::getLogConnectionConstructionDestruction())
        logLifecycle("destructor", m_remoteAddress, m_remotePort, m_description);

    forget(g_all, this);
    forget(g_tcpOut, this);

    if (UdpConnectionMT *const udp = udpConnection)
    {
        udpConnection = nullptr;
        udp->SetHandler(nullptr);
        udp->SetPassThroughData(nullptr);
        udp->Release();
    }
    if (m_service != nullptr)
    {
        m_service->removeConnection(this);
        m_service = nullptr;
    }
    if (m_connectionHandler != nullptr)
    {
        m_connectionHandler->setOwner(nullptr);
        m_connectionHandler->Release();
        m_connectionHandler = nullptr;
    }

    for (DeferredSend *const pending : m_deferredMessages)
        delete pending;
    m_deferredMessages.clear();

    static MessageDispatch::Transceiver<Connection *> s_destroyed;
    s_destroyed.emitMessage(this);

    delete m_tcpHeader;
    delete m_tcpInput;
    if (m_tcpClient != nullptr)
    {
        m_tcpClient->setConnection(nullptr);   // the TCP client must not call back into this half-destroyed object
        m_tcpClient->release();
    }
}

// only the first reason is kept (at most 511 characters)
void Connection::setDisconnectReason(char const *pattern, ...)
{
    if (!m_disconnectReason.empty())
        return;
    char text[512];
    va_list arguments;
    va_start(arguments, pattern);
    _vsnprintf(text, sizeof(text), pattern, arguments);
    va_end(arguments);
    text[sizeof(text) - 1] = '\0';
    m_disconnectReason = text;
}

void Connection::setDisconnecting()
{
    m_disconnecting = true;
}

// once only; the UDP connection is detached before it is told to disconnect, the object itself is deleted by the next
// NetworkHandler::update
void Connection::disconnect()
{
    if (m_disconnecting)
        return;
    setDisconnecting();
    setDisconnectReason("Connection::disconnect explicitly called");

    const bool report = udpConnection != nullptr ? ConfigSharedNetwork::getReportUdpDisconnects() : ConfigSharedNetwork::getReportTcpDisconnects();
    if (report)
        logf("Network", "Disconnect: %s(%d) [%s:%d %s]: %s", Os::getProgramName(), static_cast<int>(Os::getProcessId()), m_remoteAddress.c_str(),
             static_cast<int>(m_remotePort), m_description.c_str(), m_disconnectReason.c_str());

    onConnectionClosed(this);

    if (UdpConnectionMT *const udp = udpConnection)
    {
        udp->SetHandler(nullptr);
        udp->SetPassThroughData(nullptr);
        udpConnection = nullptr;
        udp->Disconnect();
        udp->Release();
    }
    NetworkHandler::disconnectConnection(this);
}

// the deferred messages go out once the UDP connection is up
void Connection::flush()
{
    if (udpConnection == nullptr || udpConnection->GetStatus() != UdpConnection::cStatusConnected || m_deferredMessages.empty())
        return;
    for (DeferredSend *const pending : m_deferredMessages)
    {
        m_deferredDataSize -= pending->getSize();
        pending->flush(this);
        delete pending;
    }
    m_deferredMessages.clear();
}

int Connection::flushAndConfirmAllData()
{
    return udpConnection != nullptr ? udpConnection->TotalPendingBytes() : 0;
}

const std::string &Connection::getRemoteAddress() const
{
    return m_remoteAddress;
}

unsigned short Connection::getRemotePort() const
{
    return m_remotePort;
}

const UdpConnectionMT *Connection::getUdpConnection() const
{
    return udpConnection;
}

UdpConnectionMT *Connection::getUdpConnection()
{
    return udpConnection;
}

uint16_t Connection::getServerSyncStampShort() const
{
    return udpConnection != nullptr ? udpConnection->ServerSyncStampShort() : 0;
}

uint32_t Connection::getServerSyncStampLong() const
{
    return udpConnection != nullptr ? udpConnection->ServerSyncStampLong() : 0;
}

void Connection::install()   // a jump to TcpClient::install
{
    TcpClient::install();
}

void Connection::onConnectionOverflowing(unsigned int pendingTotal)
{
    Warning("Connection with %s is overflowing. There are %lu bytes pending! The overflow limit is set to %d", m_remoteAddress.c_str(), pendingTotal,
            m_overflowLimit);
    setDisconnectReason("Connection::onConnectionOverflowing called");
    disconnect();
}

// the service forgets the connection; the reason names the UDP library's disconnect reason when there is one
void Connection::onConnectionClosed(Connection *)
{
    if (Service *const owner = getService())
        owner->onConnectionClosed(this);

    if (udpConnection == nullptr)
        setDisconnectReason("Connection::onConnectionClosed called");
    else
    {
        const int reason = udpConnection->GetDisconnectReason();
        setDisconnectReason("Connection::onConnectionClosed (udplibrary:%s)", UdpDisconnectReasonName(reason));
        if (ConfigSharedNetwork::getFatalOnConnectionClosed())
            Fatal("Connection closed %s", UdpDisconnectReasonName(reason));
    }

    if (ConfigSharedNetwork::getLogConnectionOpenedClosed())
        logLifecycle("onConnectionClosed()", m_remoteAddress, m_remotePort, m_description);
}

// When another UDP connection is already attached the original detaches and releases the NEW one before attaching it
// anyway (its cleanup calls take the argument); kept as found.
void Connection::onConnectionOpened(UdpConnectionMT *opened)
{
    if (udpConnection != nullptr && udpConnection != opened)
    {
        udpConnection = nullptr;
        opened->SetHandler(nullptr);
        opened->SetPassThroughData(nullptr);
        opened->Release();
    }

    udpConnection = opened;
    if (opened != nullptr)
    {
        opened->SetPassThroughData(this);
        udpConnection->SetHandler(m_connectionHandler);
        onConnectionOpened();
        flush();
    }

    if (ConfigSharedNetwork::getLogConnectionOpenedClosed())
        logLifecycle("onConnectionOpened()", m_remoteAddress, m_remotePort, m_description);
}

// pending UDP bytes + deferred bytes + what is about to be sent, against the overflow limit
void Connection::checkOverflow(const unsigned int extra)
{
    if (udpConnection == nullptr || m_overflowLimit <= 0)
        return;
    const int total = udpConnection->TotalPendingBytes() + m_deferredDataSize + static_cast<int>(extra);
    if (total > m_overflowLimit)
        onConnectionOverflowing(static_cast<unsigned int>(total));
}

// TCP framing -- a 4-byte little-endian length, then that many bytes; complete messages are queued like UDP ones
void Connection::receive(const unsigned char *const stream, int count)
{
    if (count < 1)
        return;

    const unsigned char *cursor = stream;
    const unsigned char *const end = stream + count;
    while (cursor < end)
    {
        const int available = static_cast<int>(end - cursor);
        const int headerHave = static_cast<int>(m_tcpHeader->getSize());
        if (headerHave < 4)
        {
            if (available < 4)
            {
                m_tcpHeader->put(cursor, static_cast<std::size_t>(available));
                return;
            }
            m_tcpHeader->put(cursor, static_cast<std::size_t>(4 - headerHave));
            cursor += 4 - headerHave;
        }

        int announced = 0;
        Archive::ReadIterator header = m_tcpHeader->begin();
        header.get(&announced, sizeof(announced));
        const int missing = announced - static_cast<int>(m_tcpInput->getSize());
        const int left = static_cast<int>(end - cursor);

        if (missing == 0)
        {
            m_tcpInput->clear();
            m_tcpHeader->clear();
        }
        else if (left >= missing)
        {
            m_tcpInput->put(cursor, static_cast<std::size_t>(missing));
            cursor += missing;
            NetworkHandler::onReceive(this, m_tcpInput->getBuffer(), static_cast<int>(m_tcpInput->getSize()));
            m_tcpInput->clear();
            m_tcpHeader->clear();
        }
        else if (left > 0)
        {
            m_tcpInput->put(cursor, static_cast<std::size_t>(left));
            return;
        }
    }
}

// statistics (not for the network-log connection), then onReceive
void Connection::receive(const Archive::ByteStream &message)
{
    const int interval = g_statsInterval.get();
    const bool countMessages = g_countMessages.get();

    if (!isNetLogConnection())
    {
        if (countMessages)
            reportReceive(message);
        if (interval > 0)
        {
            RateReport rates{ m_bytesReceived, m_recvBytesReportInterval, m_lastRecvTime, m_lastRecvReportTime, m_recvPeakBytesPerSecond,
                              m_recvAverageBytesPerSecond };
            const std::string channel = updateRates(rates, static_cast<int>(message.getSize()), m_connectionStartTime, interval,
                                                    "Network:ConnectionStatsRecv:", getRemoteAddress(), getRemotePort());
            if (!channel.empty() && m_managerHandler->getRecvCompressedByteCount() > 0)
                logf(channel, "Compression Ratio: %.2f : 1.0 - Recv(%d / %d)", m_managerHandler->getCompressionRatio(),
                     m_managerHandler->getRecvUncompressedByteCount(), m_managerHandler->getRecvCompressedByteCount());
        }
    }

    onReceive(message);
}

void Connection::reportReceive(const Archive::ByteStream &)
{
}

void Connection::reportSend(const Archive::ByteStream &)
{
}

// frame totals always; with a statistics interval also the size warning and the send rates (not for the network-log connection)
void Connection::reportSend(const int byteCount)
{
    NetworkHandler::reportBytesSent(byteCount);

    const int warnAbove = g_packetSizeWarning.get();
    const int interval = g_statsInterval.get();
    if (interval <= 0 || isNetLogConnection())
        return;

    if (warnAbove > 0 && byteCount > warnAbove)
        logf("Network:ExcessiveMessageSize", "large packet (%d bytes) send request exceeds warning threshold %d defined as SharedNetwork/packetSizeWarnThreshold",
             byteCount, warnAbove);

    RateReport rates{ m_bytesSent, m_sendBytesReportInterval, m_lastSendTime, m_lastSendReportTime, m_sendPeakBytesPerSecond,
                      m_sendAverageBytesPerSecond };
    const std::string channel =
        updateRates(rates, byteCount, m_connectionStartTime, interval, "Network:ConnectionStatsSend:", getRemoteAddress(), getRemotePort());
    if (!channel.empty() && m_managerHandler->getSendCompressedByteCount() > 0)
        logf(channel, "Compression Ratio: %.2f : 1.0 Send(%d / %d)", m_managerHandler->getCompressionRatio(),
             m_managerHandler->getSendUncompressedByteCount(), m_managerHandler->getSendCompressedByteCount());
}

// statistics and traffic log, overflow check for reliable sends, then TCP, connected UDP (channel reliable 1 or
// unreliable), or the deferred list
void Connection::send(const Archive::ByteStream &message, const bool reliable)
{
    if (NetworkHandler::removing())
        return;

    if (NetworkHandler::getCurrentFrame() != m_currentFrame)
        m_pendingPackets.clear();

    const bool countMessages = g_countMessages.get();
    const unsigned char *const bytes = message.getBuffer();
    const int size = static_cast<int>(message.getSize());

    if (!isNetLogConnection())
    {
        if (countMessages)
            reportSend(message);
        reportSend(size);
        if (g_logTraffic.get())
            logf(channelFor("Network:Send:", getRemoteAddress(), getRemotePort()), "%s", describeBytes(bytes, message.getSize()).c_str());
    }

    const UdpChannel channel = reliable ? cUdpChannelReliable1 : cUdpChannelUnreliable;
    if (reliable)
        checkOverflow(static_cast<unsigned int>(size));
    flush();

    if (m_tcpClient != nullptr)
    {
        m_tcpClient->send(bytes, size);
        return;
    }
    if (udpConnection != nullptr && udpConnection->GetStatus() == UdpConnection::cStatusConnected)
    {
        udpConnection->Send(channel, bytes, size);
        return;
    }

    m_deferredMessages.push_back(new DeferredSendArchive(message));
    m_deferredDataSize += size;
    if (ConfigSharedNetwork::getLogConnectionDeferredMessagesWarning())
        reportDeferredMessages();
}

// a packet shared by several connections (never over TCP); the overflow check comes after the send here
void Connection::sendSharedPacket(const LogicalPacket *shared, const bool reliable)
{
    if (NetworkHandler::removing())
        return;

    if (shared != nullptr)
        reportSend(shared->GetDataLen());
    const UdpChannel channel = reliable ? cUdpChannelReliable1 : cUdpChannelUnreliable;
    flush();

    if (udpConnection != nullptr && udpConnection->GetStatus() == UdpConnection::cStatusConnected)
        udpConnection->Send(channel, shared);
    else
    {
        m_deferredMessages.push_back(new DeferredSendLogicalPacket(shared));
        m_deferredDataSize += shared->GetDataLen();
        if (ConfigSharedNetwork::getLogConnectionDeferredMessagesWarning())
            reportDeferredMessages();
    }

    if (reliable)
        checkOverflow(static_cast<unsigned int>(shared->GetDataLen()));
}

void Connection::onConnectionStalled(const unsigned long stalledMs)
{
    logf("Network", "Connection stalled with %d bytes pending for %d milliseconds", udpConnection->TotalPendingBytes(), static_cast<int>(stalledMs));
}

void Connection::setNoDataTimeout(const int timeoutMs)
{
    udpConnection->SetNoDataTimeout(timeoutMs);
}

void Connection::setOverflowLimit(const int limit)
{
    m_overflowLimit = limit;
}

TcpClient *Connection::getTcpClient()
{
    return m_tcpClient;
}

void Connection::setTcpClientPendingSendAllocatedSizeLimit(const unsigned int bytes)
{
    if (m_tcpClient != nullptr)
        m_tcpClient->setPendingSendAllocatedSizeLimit(bytes);
}

Service *Connection::getService()
{
    return m_service;
}

void Connection::setService(Service *owner)
{
    m_service = owner;
}

int Connection::getPendingBytes() const
{
    return udpConnection != nullptr ? udpConnection->TotalPendingBytes() : 0;
}

// every remaining connection is closed and deleted (front first), then the TCP layer goes
void Connection::remove()
{
    while (!g_all.empty())
    {
        Connection *const closing = g_all.front();
        forget(g_tcpOut, closing);
        closing->onConnectionClosed();
        delete closing;   // the destructor takes it out of g_all
    }
    TcpClient::remove();
}

// fields of the reliable-1 channel status (channel 4)
namespace
{
    UdpChannelStatus reliableStatus(const UdpConnectionMT &udp)
    {
        UdpChannelStatus status;
        udp.GetChannelStatus(cUdpChannelReliable1, &status);
        return status;
    }
}

int Connection::getOldestUnacknowledgedAge() const
{
    return udpConnection != nullptr ? reliableStatus(*udpConnection).oldestUnacknowledgedAge : 0;
}

int Connection::getCongestionWindowSize() const
{
    return udpConnection != nullptr ? reliableStatus(*udpConnection).congestionWindowSize : 0;
}

int Connection::getAckAveragePing() const
{
    return udpConnection != nullptr ? reliableStatus(*udpConnection).ackAveragePing : 0;
}

int Connection::getLastSend() const
{
    return udpConnection != nullptr ? udpConnection->LastSend() : 0;
}

int Connection::getLastReceive() const
{
    return udpConnection != nullptr ? udpConnection->LastReceive() : 0;
}

void Connection::describeConnection(const std::string &text)
{
    m_description = text;
}

const std::string &Connection::getConnectionDescription() const
{
    return m_description;
}

// TCP keep-alives of every connection, then an update of each outgoing TCP connection (over a copy of the list)
void Connection::update()
{
    for (Connection *const connection : g_all)
        if (connection->m_tcpClient != nullptr)
            connection->m_tcpClient->checkKeepalive();

    const std::vector<Connection *> outgoing(g_tcpOut);
    for (Connection *const connection : outgoing)
        if (connection->m_tcpClient != nullptr)
            connection->m_tcpClient->update();
}

std::string const &Connection::getDisconnectReason() const
{
    return m_disconnectReason;
}

// a line every <interval> deferred messages.  The original divides by the interval unguarded; an interval of 0 never
// logs here.
void Connection::reportDeferredMessages() const
{
    if (m_deferredMessages.empty())
        return;
    const unsigned int every = static_cast<unsigned int>(ConfigSharedNetwork::getLogConnectionDeferredMessagesWarningInterval());
    if (every == 0 || m_deferredMessages.size() % every != 0)
        return;
    logf("Connection", "deferred message count(%i) %s(%d) [%s:%d %s]", static_cast<int>(m_deferredMessages.size()), Os::getProgramName(),
         static_cast<int>(Os::getProcessId()), m_remoteAddress.c_str(), static_cast<int>(m_remotePort), m_description.c_str());
}

bool Connection::isNetLogConnection() const
{
    return false;
}

int Connection::getConnectionCountForTesting()
{
    return static_cast<int>(g_all.size());
}
