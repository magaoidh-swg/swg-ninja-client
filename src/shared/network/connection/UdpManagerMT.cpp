// UdpManagerMT.cpp -- see UdpManagerMT.h.
#include "UdpManagerMT.h"

#include "Address.h"
#include "LogicalPacket.h"
#include "UdpConnectionMT.h"
#include "UdpLibraryMT.h"
#include "UdpManager.h"

#include <cstring>

// ---------------------------------------------------------------------------------------------------------------------------------
// Params (defaults: UdpManager::Params::Params)
// ---------------------------------------------------------------------------------------------------------------------------------

UdpManagerMT::ReliableParams::ReliableParams()
    : maxOutstandingBytes(204800)
    , maxOutstandingPackets(400)
    , maxInstandingPackets(400)
    , fragmentSize(0)
    , resendDelayAdjust(300)
    , resendDelayPercent(125)
    , congestionWindowMinimum(0)
    , processOnSend(false)
{
}

UdpManagerMT::Params::Params()
    : handler(0)
    , maxConnections(10)
    , port(0)
    , outgoingBufferSize(65536)
    , incomingBufferSize(65536)
    , packetHistoryMax(100)
    , keepAliveDelay(0)
    , allowPortRemapping(true)
    , icmpErrorRetryPeriod(5000)
    , noDataTimeout(0)
    , oldestUnacknowledgedTimeout(90000)
    , reliableOverflowBytes(0)
    , maxDataHoldTime(50)
    , maxDataHoldSize(-1)
    , maxRawPacketSize(512)
    , hashTableSize(100)
    , clockSyncDelay(0)
    , pooledPacketMax(1000)
    , pooledPacketInitial(0)
    , pooledPacketSize(-1)
    , processIcmpErrors(true)
    , connectAttemptDelay(1000)
    , crcBytes(0)
    , userSuppliedEncryptExpansionBytes(0)
    , allowIncomingConnections(false)
{
    std::memset(bindIpAddress, 0, sizeof(bindIpAddress));
    encryptMethod[0] = cEncryptMethodNone;
    encryptMethod[1] = cEncryptMethodNone;
}

namespace
{
    // The repository's UdpManager (src/shared/network/UdpLibrary) takes its own parameter block.  Everything it can honour is mapped
    // one-to-one; the rest of the original Params fields are dropped (see UdpManagerMT.h).
    UdpManagerParams toLibraryParams(const UdpManagerMT::Params &p)
    {
        UdpManagerParams u;
        u.port = p.port;
        u.maxConnections = p.maxConnections;
        u.maxRawPacketSize = p.maxRawPacketSize;
        u.crcBytes = p.crcBytes;
        u.encryptMethod[0] = p.encryptMethod[0];
        u.encryptMethod[1] = p.encryptMethod[1];
        u.keepAliveDelay = p.keepAliveDelay;
        u.noDataTimeout = p.noDataTimeout;
        u.clockSyncDelay = p.clockSyncDelay;
        u.connectAttemptDelay = p.connectAttemptDelay;
        u.maxDataHoldTime = p.maxDataHoldTime;
        u.oldestUnacknowledgedTimeout = p.oldestUnacknowledgedTimeout;
        u.reliableOverflowBytes = p.reliableOverflowBytes;
        u.userSuppliedEncryptExpansionBytes = p.userSuppliedEncryptExpansionBytes;
        for (int i = 0; i < 4; ++i)
        {
            u.reliable[i].maxOutstandingBytes = p.reliable[i].maxOutstandingBytes;
            u.reliable[i].maxOutstandingPackets = p.reliable[i].maxOutstandingPackets;
            u.reliable[i].maxInstandingPackets = p.reliable[i].maxInstandingPackets;
            u.reliable[i].fragmentSize = p.reliable[i].fragmentSize;
            u.reliable[i].resendDelayAdjust = p.reliable[i].resendDelayAdjust;
            u.reliable[i].resendDelayPercent = p.reliable[i].resendDelayPercent;
            u.reliable[i].congestionWindowMinimum = p.reliable[i].congestionWindowMinimum;
            u.reliable[i].processOnSend = p.reliable[i].processOnSend;
        }
        u.allowIncomingConnections = p.allowIncomingConnections;
        u.bindLoopbackOnly = (std::strcmp(p.bindIpAddress, "127.0.0.1") == 0);
        return u;
    }

    // the UdpConnectionMT the connection's pass-through slot (+0x34) holds (UdpManagerHandlerInternal passes it on to the handler ..); NULL before the
    // connection is wrapped (the sharedNetwork handler functions do not use it)
    UdpConnectionMT *wrapperOf(UdpConnection *connection)
    {
        return connection ? static_cast<UdpConnectionMT *>(connection->GetPassThroughData()) : 0;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// UdpManagerMT
// ---------------------------------------------------------------------------------------------------------------------------------

UdpManagerMT::UdpManagerMT(Params *params)
    : m_refCount(1)
    , m_udpManager(0)
    , m_handler(params->handler)
{
    SharedNetworkSupport::Guard lock(UdpLibraryMT::getMutex());
    m_udpManager = new UdpManager(toLibraryParams(*params));
    if (m_handler)
    {
        UdpManagerHandlerInternal *const handler = m_handler;
        UdpManagerMT *const self = this;
        m_udpManager->onConnectRequest = [handler, self](UdpConnection *connection) { handler->OnConnectRequest(connection, self); };
        // UdpManager::Params::handler is also what the encrypt methods 1 and 2 call: the client ManagerHandler compresses there and keeps the byte
        // totals the net status window shows (without these callbacks the library compresses inside its codec and never reaches the handler)
        UdpUserSuppliedHandler &passes = m_udpManager->userSupplied;
        passes.encrypt = [handler](UdpConnection *c, uint8_t *dest, const uint8_t *src, int len) { return handler->OnUserSuppliedEncrypt(wrapperOf(c), dest, src, len); };
        passes.decrypt = [handler](UdpConnection *c, uint8_t *dest, const uint8_t *src, int len) { return handler->OnUserSuppliedDecrypt(wrapperOf(c), dest, src, len); };
        passes.encrypt2 = [handler](UdpConnection *c, uint8_t *dest, const uint8_t *src, int len) { return handler->OnUserSuppliedEncrypt2(wrapperOf(c), dest, src, len); };
        passes.decrypt2 = [handler](UdpConnection *c, uint8_t *dest, const uint8_t *src, int len) { return handler->OnUserSuppliedDecrypt2(wrapperOf(c), dest, src, len); };
    }
    UdpLibraryMT::registerUdpManager(m_udpManager);
}

UdpManagerMT::~UdpManagerMT()
{
    SharedNetworkSupport::Guard lock(UdpLibraryMT::getMutex());
    UdpLibraryMT::unregisterUdpManager(m_udpManager);
    m_udpManager->onConnectRequest = nullptr;      // the original clears the manager's handler pointer
    m_udpManager->userSupplied = UdpUserSuppliedHandler();
    UdpLibraryMT::releaseUdpManager(m_udpManager);
    m_udpManager = 0;
}

void UdpManagerMT::AddRef()
{
    SharedNetworkSupport::Guard lock(UdpLibraryMT::getMutex());
    ++m_refCount;
}

void UdpManagerMT::Release()
{
    SharedNetworkSupport::Guard lock(UdpLibraryMT::getMutex());
    if (--m_refCount == 0)
        delete this;
}

void UdpManagerMT::GiveTime()
{
    if (!UdpLibraryMT::getUseNetworkThread())
        m_udpManager->GiveTime();
}

UdpConnectionMT *UdpManagerMT::EstablishConnection(char const *serverAddress, int serverPort, int timeout)
{
    (void)timeout;      // the repository's UdpManager has no per-connection establish timeout (UdpManagerParams::connectTimeout is manager wide)
    SharedNetworkSupport::Guard lock(UdpLibraryMT::getMutex());
    // the library's EstablishConnection takes dotted-decimal text only; the original resolved host names itself (gethostbyname)
    Address resolved(serverAddress ? serverAddress : "", 0);
    UdpConnection *connection = m_udpManager->EstablishConnection(resolved.getHostAddress().c_str(), static_cast<uint16_t>(serverPort));
    if (connection)
        return UdpConnectionMT::wrap(connection, this);
    return 0;
}

LogicalPacket const *UdpManagerMT::CreatePacket(void const *data, int dataLen, void const *data2, int dataLen2)
{
    SharedNetworkSupport::Guard lock(UdpLibraryMT::getMutex());
    return LogicalPacket::CreateQuickLogicalPacket(data, dataLen, data2, dataLen2);
}

int UdpManagerMT::GetLocalPort()
{
    SharedNetworkSupport::Guard lock(UdpLibraryMT::getMutex());
    return m_udpManager->GetLocalPort();
}

void UdpManagerMT::ClearHandler()
{
    m_udpManager->onConnectRequest = nullptr;
    m_udpManager->userSupplied = UdpUserSuppliedHandler();
    m_handler = 0;
}
