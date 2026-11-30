// UdpConnection.cpp -- see UdpConnection.h.
#include "UdpConnection.h"

#include "UdpManager.h"
#include "UdpMisc.h"

#include <algorithm>
#include <cstring>

namespace
{
    const char *const s_reasonNames[cDisconnectReasonCount] = {
        "DisconnectReasonNone", "DisconnectReasonIcmpError", "DisconnectReasonTimeout",
        "DisconnectReasonOtherSideTerminated", "DisconnectReasonManagerDeleted", "DisconnectReasonConnectFail",
        "DisconnectReasonApplication", "DisconnectReasonUnreachableConnection", "DisconnectReasonUnacknowledgedTimeout",
        "DisconnectReasonNewConnectionAttempt", "DisconnectReasonConnectionRefused", "DisconnectReasonConnectError",
        "DisconnectReasonConnectingToSelf", "DisconnectReasonReliableOverflow"};

    inline int udpMin(int a, int b) { return a < b ? a : b; }

    // CRT rand << 16 | rand as used for connect codes / encrypt codes
    uint32_t rand32()
    {
        return (UdpMisc::Random() & 0x7FFFu) << 16 | (UdpMisc::Random() & 0x7FFFu);
    }

    inline bool isHandshakePacket(const uint8_t *d, int len)
    {
        return len >= 2 && d[0] == 0 && (d[1] == cUdpPacketConnect || d[1] == cUdpPacketConfirm ||
                                         d[1] == cUdpPacketUnreachableConnection || d[1] == cUdpPacketRequestRemap);
    }
}

const char *UdpDisconnectReasonName(int reason)
{
    if (reason < 0 || reason >= cDisconnectReasonCount)
        return "DisconnectReasonUnknown";
    return s_reasonNames[reason];
}

// ------------------------------------------------------------------------------------------------------- lifetime
UdpConnection::UdpConnection(UdpManager *manager, uint32_t ip, uint16_t port, uint32_t connectCode, int timeout)
    : m_manager(manager), m_ip(ip), m_port(port), m_connectCode(connectCode)
{
    InitCommon();
    m_connectAttemptTimeout = timeout >= 0 ? timeout : manager->GetParams().connectTimeout;
    // gives itself time immediately (registered with the manager first): sends the first Connect packet
}

UdpConnection::UdpConnection(UdpManager *manager, uint32_t ip, uint16_t port, const uint8_t *connectPacket, int connectPacketLen)
    : m_manager(manager), m_ip(ip), m_port(port), m_connectCode(0)
{
    InitCommon();
    const UdpManagerParams &p = manager->GetParams();
    m_status = cStatusConnected;
    m_config.crcBytes = p.crcBytes;
    m_config.encryptMethod[0] = p.encryptMethod[0];
    m_config.encryptMethod[1] = p.encryptMethod[1];
    m_config.maxRawPacketSize = p.maxRawPacketSize;
    m_config.encryptCode = rand32();
    SetupEncryptModel();
    if (connectPacketLen >= cUdpPacketConnectSize)
        m_connectCode = UdpMisc::GetValue32(connectPacket + 6);
    ProcessRawPacket(connectPacket, connectPacketLen); // answers with the Confirm
}

UdpConnection::~UdpConnection() = default;

void UdpConnection::InitCommon()
{
    const UdpManagerParams &p = m_manager->GetParams();
    m_config = UdpConnectionConfig();
    m_config.userSuppliedExpansion[0] = p.userSuppliedEncryptExpansionBytes;
    m_config.userSuppliedExpansion[1] = p.userSuppliedEncryptExpansionBytes2;
    m_config.maxRawPacketSize = std::min<int>(p.maxRawPacketSize, cUdpHardMaxRawPacketSize); // until the Confirm arrives
    m_keepAliveDelay = p.keepAliveDelay;
    m_noDataTimeout = p.noDataTimeout;
    m_multiBuffer.assign((size_t)std::max(p.maxRawPacketSize, 16), 0);
    m_multiLen = 0;
    const int64_t now = UdpMisc::Clock();
    m_lastSendTime = 0;
    m_lastReceiveTime = now;
    m_connectStartTime = now;
    m_lastClockSyncTime = 0;
    m_lastPortAliveTime = 0;
    m_encryptExpansionBytes = 0;
    m_nextGiveTime = 0;
}

const UdpManagerParams &UdpConnection::GetManagerParams() const
{
    return m_manager->GetParams();
}

int UdpConnection::GetEncryptExpansionBytes() const
{
    return m_encryptExpansionBytes;
}

int UdpConnection::OldestUnacknowledgedTimeout() const
{
    return m_manager->GetParams().oldestUnacknowledgedTimeout;
}

void UdpConnection::OnChannelStat(Stat stat)
{
    switch (stat)
    {
    case cStatDuplicatePacketReceived: m_stats.duplicatePacketsReceived++; break;
    case cStatResentPacketAccelerated: m_stats.resentPacketsAccelerated++; m_stats.resentPackets++; break;
    case cStatResentPacketTimedOut: m_stats.resentPacketsTimedOut++; m_stats.resentPackets++; break;
    case cStatOutOfOrderPacketReceived: m_stats.outOfOrderPacketsReceived++; break;
    }
}

UdpReliableChannel *UdpConnection::GetReliable(int index)
{
    if (!m_reliable[index])
        m_reliable[index].reset(new UdpReliableChannel(index, this, m_manager->GetParams().reliable[index]));
    return m_reliable[index].get();
}

int64_t UdpConnection::TotalPendingBytes() const
{
    int64_t n = 0;
    for (const auto &r : m_reliable)
        if (r)
            n += r->QueuedBytes();
    return n;
}

bool UdpConnection::IsReliableIdle() const
{
    for (const auto &r : m_reliable)
        if (r && !r->IsIdle())
            return false;
    return m_multiLen <= 2;
}

int UdpConnection::GetAveragePing() const
{
    return m_reliable[0] ? m_reliable[0]->GetAveragePing() : 0;
}

uint32_t UdpConnection::LocalSyncStampLong() const
{
    return (uint32_t)UdpMisc::Clock();
}

int UdpConnection::ConnectionAge() const
{
    return UdpMisc::ClockElapsed(m_connectStartTime, UdpMisc::Clock());
}

void UdpConnection::GetChannelStatus(UdpChannel channel, UdpChannelStatus *status) const
{
    *status = UdpChannelStatus();
    if (channel >= cUdpChannelReliable1 && channel <= cUdpChannelReliable4)
    {
        const UdpReliableChannel *c = m_reliable[channel - cUdpChannelReliable1].get();
        if (c)
            c->GetChannelStatus(status);
    }
}

void UdpConnection::ScheduleTimeNow()
{
    // the heap re-insert at priority = manager->mPriorityQueueProcessingStamp, skipped while inside GiveTime (+0x1C0)
    if (!m_gettingTime && m_attached)
        m_nextGiveTime = m_manager->PriorityQueueProcessingStamp();
}

void UdpConnection::SetupEncryptModel()
{
    m_config.userSuppliedExpansion[0] = m_manager->GetParams().userSuppliedEncryptExpansionBytes;
    m_config.userSuppliedExpansion[1] = m_manager->GetParams().userSuppliedEncryptExpansionBytes2;
    m_encryptExpansionBytes = UdpCodec::encryptExpansionBytes(m_config);
    UdpCodec::setupEncryptModel(m_config, m_manager->GetParams().maxRawPacketSize);
}

bool UdpConnection::BindUserSuppliedPasses(UserSuppliedPasses &passes)
{
    const UdpUserSuppliedHandler &handler = m_manager->userSupplied;
    if (!handler.any())
        return false;
    UdpConnection *const self = this;
    if (handler.encrypt)
        passes.encrypt = [&handler, self](uint8_t *dest, const uint8_t *src, int len) { return handler.encrypt(self, dest, src, len); };
    if (handler.decrypt)
        passes.decrypt = [&handler, self](uint8_t *dest, const uint8_t *src, int len) { return handler.decrypt(self, dest, src, len); };
    if (handler.encrypt2)
        passes.encrypt2 = [&handler, self](uint8_t *dest, const uint8_t *src, int len) { return handler.encrypt2(self, dest, src, len); };
    if (handler.decrypt2)
        passes.decrypt2 = [&handler, self](uint8_t *dest, const uint8_t *src, int len) { return handler.decrypt2(self, dest, src, len); };
    return true;
}

void UdpConnection::ForceConnected(const UdpConnectionConfig &config)
{
    const int e0 = m_config.userSuppliedExpansion[0], e1 = m_config.userSuppliedExpansion[1];
    m_config = config;
    m_config.userSuppliedExpansion[0] = e0;
    m_config.userSuppliedExpansion[1] = e1;
    m_status = cStatusConnected;
    SetupEncryptModel();
}

void UdpConnection::AcceptIncoming(const UdpConnectionConfig &config)
{
    ForceConnected(config);
    SendConfirmPacket(config.maxRawPacketSize);
}

// ------------------------------------------------------------------------------------------------------- sending
bool UdpConnection::Send(UdpChannel channel, const void *data, int dataLen)
{
    if (m_status != cStatusConnected || dataLen == 0)
        return false;
    m_manager->CountApplicationPacketSent();
    m_stats.applicationPacketsSent++;
    const uint8_t *p = static_cast<const uint8_t *>(data);
    if (p[0] == 0)
    {
        const uint8_t zero = 0;
        return InternalSend((int)channel, &zero, 1, p, dataLen); // zero-escape on every channel
    }
    return InternalSend((int)channel, p, dataLen, nullptr, 0);
}

bool UdpConnection::InternalSend(int channel, const uint8_t *data, int dataLen, const uint8_t *data2, int dataLen2)
{
    int maxLen = m_config.maxRawPacketSize - m_encryptExpansionBytes - m_config.crcBytes;
    const int total = dataLen + dataLen2;
    if ((channel == cUdpChannelUnreliable || channel == cUdpChannelUnreliableUnbuffered) && total > maxLen)
        channel = cUdpChannelReliable1;
    else if (channel == cUdpChannelOrdered || channel == cUdpChannelOrderedUnbuffered)
    {
        maxLen -= 4;
        if (total > maxLen)
            channel = cUdpChannelReliable1;
    }
    if (channel > 7)
        return false;

    switch (channel)
    {
    case cUdpChannelUnreliable:
        BufferedSend(data, dataLen, data2, dataLen2);
        return true;
    case cUdpChannelUnreliableUnbuffered:
    {
        std::vector<uint8_t> buf(data, data + dataLen);
        if (data2) buf.insert(buf.end(), data2, data2 + dataLen2);
        PhysicalSend(buf.data(), (int)buf.size());
        return true;
    }
    case cUdpChannelOrdered:
    case cUdpChannelOrderedUnbuffered:
    {
        std::vector<uint8_t> buf(4);
        ++m_orderedCountOutgoing;
        buf[0] = 0;
        buf[1] = cUdpPacketOrdered2; // both ordered channels send type 0x1B in this build
        UdpMisc::PutValue16(buf.data() + 2, (uint16_t)m_orderedCountOutgoing);
        buf.insert(buf.end(), data, data + dataLen);
        if (data2) buf.insert(buf.end(), data2, data2 + dataLen2);
        if (channel == cUdpChannelOrdered)
            BufferedSend(buf.data(), (int)buf.size());
        else
            PhysicalSend(buf.data(), (int)buf.size());
        return true;
    }
    default:
        GetReliable(channel - cUdpChannelReliable1)->Send(data, dataLen, data2, dataLen2);
        return true;
    }
}

uint8_t *UdpConnection::BufferedSend(const uint8_t *data, int dataLen, const uint8_t *data2, int dataLen2)
{
    if (!m_attached)
        return nullptr;
    const int used = (int)m_multiLen;
    int limit = m_manager->GetParams().maxDataHoldSize;
    if (limit < 0 || m_config.maxRawPacketSize < limit)
        limit = m_config.maxRawPacketSize;
    const int total = dataLen + dataLen2;

    // diagnostics only (the original keeps no such counters): what the reliable channels hand to the connection
    if (dataLen >= 4 && data[0] == 0 && data[1] >= cUdpPacketReliable1 && data[1] < cUdpPacketAck1)
    {
        if (data[1] >= cUdpPacketFragment1)
            m_stats.fragmentsSent++;
        else
            m_stats.reliablePacketsSent++;
        if (data2 && dataLen2 >= 2 && data2[0] == 0 && data2[1] == cUdpPacketGroup)
            m_stats.groupPacketsSent++;
    }

    if (total > 0xFF || limit < total + 3)
    {
        // too big to share a multi packet: flush what is held to keep the order, then send it alone
        if (used > 2)
            FlushMultiBuffer();
        if (data2 == nullptr)
        {
            PhysicalSend(data, dataLen);
            return nullptr;
        }
        std::vector<uint8_t> joined(data, data + dataLen);
        joined.insert(joined.end(), data2, data2 + dataLen2);
        PhysicalSend(joined.data(), (int)joined.size());
        return nullptr;
    }

    bool start = false;
    if ((m_config.maxRawPacketSize - m_encryptExpansionBytes - m_config.crcBytes) < total + 1 + used)
    {
        FlushMultiBuffer();
        start = true;
    }
    else if (used == 0)
        start = true;

    if (start)
    {
        m_multiBuffer[0] = 0;
        m_multiBuffer[1] = cUdpPacketMulti;
        m_multiLen = 2;
        m_dataHoldTime = UdpMisc::Clock();
        ScheduleTimeNow();
    }

    m_multiBuffer[m_multiLen++] = (uint8_t)total;
    uint8_t *result = m_multiBuffer.data() + m_multiLen;
    if (dataLen)
        std::memcpy(m_multiBuffer.data() + m_multiLen, data, (size_t)dataLen);
    m_multiLen += (size_t)dataLen;
    if (data2 && dataLen2)
        std::memcpy(m_multiBuffer.data() + m_multiLen, data2, (size_t)dataLen2);
    m_multiLen += (size_t)dataLen2;

    if (limit <= (int)m_multiLen)
    {
        FlushMultiBuffer();
        return nullptr;
    }
    return result;
}

void UdpConnection::FlushMultiBuffer()
{
    if (m_multiLen > 2)
    {
        m_stats.multiPacketsSent++;
        const std::vector<uint8_t> copy(m_multiBuffer.begin(), m_multiBuffer.begin() + (std::ptrdiff_t)m_multiLen);
        m_multiLen = 0; // PhysicalSend does not touch the buffer; clear first so re-entrancy is harmless
        PhysicalSend(copy.data(), (int)copy.size());
        for (auto &r : m_reliable)
            if (r)
                r->ClearBufferedAck();
        return;
    }
    m_multiLen = 0;
}

void UdpConnection::PhysicalSend(const uint8_t *data, int dataLen)
{
    if (!m_attached || (m_status != cStatusConnected && m_status != cStatusDisconnectPending))
        return;
    std::vector<uint8_t> wire;
    UserSuppliedPasses passes;
    if (!UdpCodec::encode(m_config, data, dataLen, wire, BindUserSuppliedPasses(passes) ? &passes : nullptr))
        return;
    RawSend(wire.data(), (int)wire.size());
}

void UdpConnection::RawSend(const uint8_t *data, int dataLen)
{
    m_manager->ActualSend(this, data, dataLen, m_ip, m_port);
    m_stats.totalPacketsSent++;
    m_stats.totalBytesSent += (uint64_t)dataLen;
    const int64_t now = UdpMisc::Clock();
    m_lastSendTime = now;
    m_lastPortAliveTime = now;
    ScheduleTimeNow();
}

void UdpConnection::SendTerminatePacket(uint32_t connectCode, int reason)
{
    uint8_t buf[cUdpPacketTerminateSize];
    buf[0] = 0;
    buf[1] = cUdpPacketTerminate;
    UdpMisc::PutValue32(buf + 2, connectCode);
    UdpMisc::PutValue16(buf + 6, (uint16_t)reason);
    PhysicalSend(buf, sizeof(buf));
}

void UdpConnection::SendConfirmPacket(int peerMaxRawPacketSize)
{
    m_config.maxRawPacketSize = udpMin(peerMaxRawPacketSize, m_config.maxRawPacketSize);
    uint8_t buf[cUdpPacketConfirmSize];
    buf[0] = 0;
    buf[1] = cUdpPacketConfirm;
    UdpMisc::PutValue32(buf + 2, m_connectCode);
    UdpMisc::PutValue32(buf + 6, m_config.encryptCode);
    buf[10] = (uint8_t)m_config.crcBytes;
    buf[11] = (uint8_t)m_config.encryptMethod[0];
    buf[12] = (uint8_t)m_config.encryptMethod[1];
    UdpMisc::PutValue32(buf + 13, (uint32_t)m_config.maxRawPacketSize);
    RawSend(buf, sizeof(buf));
}

void UdpConnection::SendClockSync()
{
    // 00 07 | u16 timeStamp | u32 masterPing | u32 avg | u32 low | u32 high | u32 last | u64 sent+1 | u64 received
    uint8_t buf[cUdpPacketClockSyncSize];
    std::memset(buf, 0, sizeof(buf));
    buf[1] = cUdpPacketClockSync;
    const int avg = m_syncStatCount > 0 ? m_syncStatTotal / m_syncStatCount : 0;
    UdpMisc::PutValue16(buf + 2, (uint16_t)(UdpMisc::Clock() & 0xFFFF));
    UdpMisc::PutValue32(buf + 4, (uint32_t)m_syncStatMasterRoundTime);
    UdpMisc::PutValue32(buf + 8, (uint32_t)avg);
    UdpMisc::PutValue32(buf + 12, (uint32_t)m_syncStatLow);
    UdpMisc::PutValue32(buf + 16, (uint32_t)m_syncStatHigh);
    UdpMisc::PutValue32(buf + 20, (uint32_t)m_syncStatLast);
    UdpMisc::PutValue64(buf + 24, m_stats.totalPacketsSent + 1);
    UdpMisc::PutValue64(buf + 32, m_stats.totalPacketsReceived);
    m_stats.clockSyncSent++;
    PhysicalSend(buf, sizeof(buf));
}

// ------------------------------------------------------------------------------------------------------- receiving
void UdpConnection::ProcessRawPacket(const uint8_t *data, int dataLen)
{
    if (!m_attached)
        return;
    if (!(dataLen >= 2 && data[0] == 0 && data[1] == cUdpPacketUnreachableConnection))
        m_portRemapRequestStartStamp = 0;
    m_icmpErrorRetryStartStamp = 0;
    m_lastReceiveTime = UdpMisc::Clock();
    m_stats.totalPacketsReceived++;
    m_stats.totalBytesReceived += (uint64_t)(dataLen > 0 ? dataLen : 0);

    if (dataLen >= 2 && data[0] == 0 && data[1] == cUdpPacketKeepAlive)
        return; // a keep-alive only stamps lastReceive; it does not even reschedule the connection

    ScheduleTimeNow();

    if (dataLen < 1)
    {
        CallbackCorruptPacket(data, dataLen, 5);
        return;
    }

    if (isHandshakePacket(data, dataLen))
    {
        ProcessCookedPacket(data, dataLen);
        return;
    }
    if (m_status == cStatusNegotiating)
        return; // the Confirm may have been lost while the server already sends data

    std::vector<uint8_t> cooked;
    UserSuppliedPasses passes;
    switch (UdpCodec::decode(m_config, data, dataLen, cooked, BindUserSuppliedPasses(passes) ? &passes : nullptr))
    {
    case UdpCodec::cDecodeOk:
        ProcessCookedPacket(cooked.data(), (int)cooked.size());
        break;
    case UdpCodec::cDecodeCrcMismatch:
        m_stats.crcRejectedPackets++;
        if (m_handler) m_handler->OnCrcReject(this, data, dataLen);
        break;
    case UdpCodec::cDecodeTooShort:
        CallbackCorruptPacket(data, dataLen, 6);
        break;
    case UdpCodec::cDecodeBadHeader:
        CallbackCorruptPacket(data, dataLen, 3);
        break;
    default:
        CallbackCorruptPacket(data, dataLen, 4);
        break;
    }
}

void UdpConnection::CallbackCorruptPacket(const uint8_t *data, int dataLen, int reason)
{
    m_stats.corruptPackets++;
    if (m_handler) m_handler->OnCorruptPacket(this, data, dataLen, reason);
}

void UdpConnection::CallbackRoutePacket(const uint8_t *data, int dataLen)
{
    if (m_status == cStatusConnected)
    {
        m_stats.applicationPacketsReceived++;
        if (m_handler) m_handler->OnRoutePacket(this, data, dataLen);
    }
}

void UdpConnection::ProcessCookedPacket(const uint8_t *data, int dataLen)
{
    if (!m_attached)
        return;
    if (data[0] != 0 || dataLen < 2)
    {
        CallbackRoutePacket(data, dataLen);
        return;
    }

    const uint8_t type = data[1];
    switch (type)
    {
    case cUdpPacketZeroEscape:
        CallbackRoutePacket(data + 1, dataLen - 1);
        break;
    case cUdpPacketConnect:
    {
        if (dataLen < cUdpPacketConnectSize)
            break; // the original reads 14 bytes unchecked
        const uint32_t code = UdpMisc::GetValue32(data + 6);
        if (m_status == cStatusNegotiating)
        {
            // a Connect from the peer we are connecting to (usually: ourselves). The terminate goes through PhysicalSend,
            // which does nothing while negotiating.
            SendTerminatePacket(code, code == m_connectCode ? cDisconnectReasonConnectingToSelf : cDisconnectReasonConnectError);
            break;
        }
        if (code == m_connectCode)
            SendConfirmPacket((int)UdpMisc::GetValue32(data + 10));
        else
            InternalDisconnect(0, cDisconnectReasonNewConnectionAttempt);
        break;
    }
    case cUdpPacketConfirm:
    {
        if (dataLen < cUdpPacketConfirmSize)
            break; // the original reads 17 bytes unchecked
        const uint32_t code = UdpMisc::GetValue32(data + 2);
        if (m_status == cStatusNegotiating && m_connectCode == code)
        {
            m_config.encryptCode = UdpMisc::GetValue32(data + 6);
            m_config.crcBytes = data[10];
            m_config.encryptMethod[0] = (EncryptMethod)data[11];
            m_config.encryptMethod[1] = (EncryptMethod)data[12];
            m_config.maxRawPacketSize = (int)UdpMisc::GetValue32(data + 13); // not clamped in the original
            SetupEncryptModel();
            m_status = cStatusConnected;
            if (m_handler) m_handler->OnConnectComplete(this);
        }
        break;
    }
    case cUdpPacketMulti:
    {
        const uint8_t *ptr = data + 2;
        const uint8_t *endPtr = data + dataLen;
        while (ptr < endPtr)
        {
            const int len = *ptr++;
            const uint8_t *next = ptr + len;
            if (next > endPtr)
                CallbackCorruptPacket(data, dataLen, 1);
            else
                ProcessCookedPacket(ptr, len);
            ptr = next;
        }
        break;
    }
    case cUdpPacketTerminate:
    {
        if (dataLen < 6)
            break;
        if (dataLen >= 8)
            m_otherSideDisconnectReason = UdpMisc::GetValue16(data + 6);
        if (m_connectCode == UdpMisc::GetValue32(data + 2))
        {
            SetSilentDisconnect(true);
            InternalDisconnect(0, cDisconnectReasonOtherSideTerminated);
        }
        break;
    }
    case cUdpPacketClockSync:
    {
        // ignored while the application has not given the manager time for over a second
        if (m_manager->ProcessingInducedLag() > 1000 || dataLen < cUdpPacketClockSyncSize)
            break;
        uint8_t buf[cUdpPacketClockSyncSize];
        buf[0] = 0;
        buf[1] = cUdpPacketClockReflect;
        buf[2] = data[2];
        buf[3] = data[3];                                                    // timeStamp echoed
        UdpMisc::PutValue32(buf + 4, LocalSyncStampLong());                  // serverSyncStampLong
        std::memcpy(buf + 8, data + 24, 8);                                  // yourSent  = peer's ourSent
        std::memcpy(buf + 16, data + 32, 8);                                 // yourReceived = peer's ourReceived
        UdpMisc::PutValue64(buf + 24, m_stats.totalPacketsSent);             // ourSent
        UdpMisc::PutValue64(buf + 32, m_stats.totalPacketsReceived);         // ourReceived
        PhysicalSend(buf, sizeof(buf));
        break;
    }
    case cUdpPacketClockReflect:
    {
        if (m_manager->ProcessingInducedLag() > 1000 || dataLen < cUdpPacketClockSyncSize)
            break;
        const uint16_t timeStamp = UdpMisc::GetValue16(data + 2);
        const uint32_t serverSyncStampLong = UdpMisc::GetValue32(data + 4);
        const uint16_t curStamp = (uint16_t)(UdpMisc::Clock() & 0xFFFF);
        const int roundTime = UdpMisc::SyncStampShortDeltaTime(timeStamp, curStamp);
        ++m_syncStatCount;
        m_syncStatTotal += roundTime;
        if (m_syncStatLow == 0 || roundTime < m_syncStatLow)
            m_syncStatLow = roundTime;
        if (m_syncStatHigh < roundTime)
            m_syncStatHigh = roundTime;
        m_syncStatLast = roundTime;
        const int elapsed = UdpMisc::ClockElapsed(m_syncStatMasterFixupTime, UdpMisc::Clock());
        if ((roundTime <= m_syncStatMasterRoundTime + 20 || elapsed > 120000) &&
            (roundTime < m_syncStatMasterRoundTime * 2 || elapsed > 240000))
        {
            m_syncTimeDelta = (uint32_t)(roundTime / 2) - LocalSyncStampLong() + serverSyncStampLong;
            m_syncStatMasterFixupTime = UdpMisc::Clock();
            m_syncStatMasterRoundTime = roundTime;
        }
        break;
    }
    case cUdpPacketReliable1: case cUdpPacketReliable1 + 1: case cUdpPacketReliable1 + 2: case cUdpPacketReliable1 + 3:
    case cUdpPacketFragment1: case cUdpPacketFragment1 + 1: case cUdpPacketFragment1 + 2: case cUdpPacketFragment1 + 3:
        GetReliable((type - cUdpPacketReliable1) & 3)->ReliablePacket(data, dataLen);
        break;
    case cUdpPacketAck1: case cUdpPacketAck1 + 1: case cUdpPacketAck1 + 2: case cUdpPacketAck1 + 3:
        m_stats.acksReceived++;
        if (m_reliable[type - cUdpPacketAck1])
            m_reliable[type - cUdpPacketAck1]->AckPacket(data, dataLen);
        break;
    case cUdpPacketAckAll1: case cUdpPacketAckAll1 + 1: case cUdpPacketAckAll1 + 2: case cUdpPacketAckAll1 + 3:
        m_stats.acksReceived++;
        if (m_reliable[type - cUdpPacketAckAll1])
            m_reliable[type - cUdpPacketAckAll1]->AckAllPacket(data, dataLen);
        break;
    case cUdpPacketGroup:
    {
        const uint8_t *ptr = data + 2;
        const uint8_t *endPtr = data + dataLen;
        while (ptr < endPtr)
        {
            uint32_t len = 0;
            const size_t k = UdpMisc::GetVariableValueChecked(ptr, (size_t)(endPtr - ptr), &len);
            if (k == 0 || (int64_t)len > (int64_t)(endPtr - ptr) - (int64_t)k)
            {
                CallbackCorruptPacket(data, dataLen, 1);
                break;
            }
            ptr += k;
            ProcessCookedPacket(ptr, (int)len);
            ptr += len;
        }
        break;
    }
    case cUdpPacketOrdered:
    case cUdpPacketOrdered2:
    {
        if (dataLen < 4)
            break;
        uint16_t &last = m_orderedStampLast[type - cUdpPacketOrdered];
        const uint16_t stamp = UdpMisc::GetValue16(data + 2);
        int diff = (int)stamp - (int)last;
        if (diff < 1)
            diff += 0x10000; // equal also strips duplicates
        if (diff > 29999)
        {
            m_stats.orderRejectedPackets++;
            return;
        }
        last = stamp;
        CallbackRoutePacket(data + 4, dataLen - 4);
        break;
    }
    case cUdpPacketUnreachableConnection:
    {
        if (m_manager->GetParams().allowPortRemapping)
        {
            if (m_portRemapRequestStartStamp == 0)
                m_portRemapRequestStartStamp = UdpMisc::Clock();
            const int64_t d = UdpMisc::Clock() - m_portRemapRequestStartStamp;
            if (d >= 0 && d < 5000)
            {
                uint8_t buf[10];
                buf[0] = 0;
                buf[1] = cUdpPacketRequestRemap;
                UdpMisc::PutValue32(buf + 2, m_connectCode);
                UdpMisc::PutValue32(buf + 6, m_config.encryptCode);
                RawSend(buf, sizeof(buf)); // unencrypted: the peer has no connection to decrypt with
                return;
            }
        }
        InternalDisconnect(0, cDisconnectReasonUnreachableConnection);
        break;
    }
    default:
        // 00 04 Big, 00 06 KeepAlive, 00 1C PortAlive, 00 1E RequestRemap and unknown types: ignored
        break;
    }
}

// ------------------------------------------------------------------------------------------------------- lifetime
void UdpConnection::Disconnect(int reason, int flushTimeout)
{
    if (m_status == cStatusDisconnected)
        return;
    if (m_status == cStatusConnected)
        FlushMultiBuffer();
    InternalDisconnect(flushTimeout, reason);
}

void UdpConnection::InternalDisconnect(int flushTimeout, int reason)
{
    const Status oldStatus = m_status;
    const bool wasAttached = m_attached;
    m_disconnectReason = reason;
    if (oldStatus == cStatusNegotiating)
        flushTimeout = 0;
    if (wasAttached)
    {
        if (flushTimeout > 0)
        {
            FlushMultiBuffer();
            m_disconnectFlushStamp = UdpMisc::Clock();
            m_disconnectFlushTimeout = flushTimeout;
            ScheduleTimeNow();
            if (m_status == cStatusDisconnectPending)
                return;
            m_status = cStatusDisconnectPending;
            return;
        }
        if (!m_silentDisconnect && (oldStatus == cStatusConnected || oldStatus == cStatusDisconnectPending))
            SendTerminatePacket(m_connectCode, reason);
        m_manager->RemoveConnection(this);
        m_attached = false;
    }
    m_status = cStatusDisconnected;
    if (oldStatus != cStatusDisconnected && wasAttached && m_handler)
        m_handler->OnTerminated(this);
}

void UdpConnection::PortUnreachable()
{
    const UdpManagerParams &p = m_manager->GetParams();
    if (!p.processIcmpErrors || !(p.processIcmpErrorsDuringNegotiating || m_status != cStatusNegotiating))
        return;
    if (p.icmpErrorRetryPeriod != 0)
    {
        if (m_icmpErrorRetryStartStamp == 0)
        {
            m_icmpErrorRetryStartStamp = UdpMisc::Clock();
            return;
        }
        if (UdpMisc::ClockElapsed(m_icmpErrorRetryStartStamp, UdpMisc::Clock()) < p.icmpErrorRetryPeriod)
            return;
    }
    InternalDisconnect(0, cDisconnectReasonIcmpError);
}

void UdpConnection::GiveTime()
{
    if (!m_attached)
        return;
    m_gettingTime = true;
    InternalGiveTime();
    m_gettingTime = false;
}

void UdpConnection::InternalGiveTime()
{
    const UdpManagerParams &params = m_manager->GetParams();
    int nextSchedule = 600000;
    m_stats.giveTimeIterations++;

    if (m_flaggedPortUnreachable)
    {
        m_flaggedPortUnreachable = false;
        PortUnreachable();
    }

    if (m_status == cStatusNegotiating)
    {
        if (m_connectAttemptTimeout > 0 && ConnectionAge() > m_connectAttemptTimeout)
        {
            InternalDisconnect(0, cDisconnectReasonConnectFail);
            return;
        }
        if (UdpMisc::ClockElapsed(m_lastSendTime, UdpMisc::Clock()) >= params.connectAttemptDelay)
        {
            uint8_t buf[cUdpPacketConnectSize];
            buf[0] = 0;
            buf[1] = cUdpPacketConnect;
            UdpMisc::PutValue32(buf + 2, cUdpProtocolVersion);
            UdpMisc::PutValue32(buf + 6, m_connectCode);
            UdpMisc::PutValue32(buf + 10, (uint32_t)params.maxRawPacketSize);
            RawSend(buf, sizeof(buf));
            nextSchedule = udpMin(nextSchedule, params.connectAttemptDelay);
        }
    }
    else if (m_status == cStatusConnected || m_status == cStatusDisconnectPending)
    {
        // clock sync
        if (params.clockSyncDelay > 0)
        {
            int elapsed = UdpMisc::ClockElapsed(m_lastClockSyncTime, UdpMisc::Clock());
            if (elapsed > params.clockSyncDelay || (m_syncStatMasterRoundTime > 3000 && elapsed > 2000) ||
                (m_syncStatMasterRoundTime > 1000 && elapsed > 5000) || (m_syncStatCount < 2 && elapsed > 10000))
            {
                SendClockSync();
                m_lastClockSyncTime = UdpMisc::Clock();
                elapsed = 0;
            }
            nextSchedule = udpMin(nextSchedule, params.clockSyncDelay - elapsed);
        }

        // reliable channels
        int totalPendingBytes = 0;
        for (int i = 0; i < cUdpReliableChannelCount; ++i)
        {
            if (m_reliable[i])
            {
                totalPendingBytes += m_reliable[i]->OverflowBytes();
                const int myNext = m_reliable[i]->GiveTime();
                if (!m_attached)
                    return; // the channel may have disconnected us (unacknowledged timeout)
                nextSchedule = udpMin(nextSchedule, myNext);
            }
        }
        if (params.reliableOverflowBytes != 0 && params.reliableOverflowBytes <= totalPendingBytes)
        {
            InternalDisconnect(0, cDisconnectReasonReliableOverflow);
            return;
        }

        // multi buffer hold time
        if (m_multiLen > 2)
        {
            const int elapsed = UdpMisc::ClockElapsed(m_dataHoldTime, UdpMisc::Clock());
            if (elapsed < params.maxDataHoldTime)
                nextSchedule = udpMin(nextSchedule, params.maxDataHoldTime - elapsed);
            else
                FlushMultiBuffer();
        }

        // keep alive
        int elapsed = UdpMisc::ClockElapsed(m_lastSendTime, UdpMisc::Clock());
        if (m_keepAliveDelay > 0)
        {
            if (elapsed >= m_keepAliveDelay)
            {
                const uint8_t ka[2] = {0, cUdpPacketKeepAlive};
                m_stats.keepAlivesSent++;
                PhysicalSend(ka, 2);
                elapsed = 0;
            }
            nextSchedule = udpMin(nextSchedule, m_keepAliveDelay - elapsed);
        }

        // port alive
        if (params.portAliveDelay > 0)
        {
            int portElapsed = UdpMisc::ClockElapsed(m_lastPortAliveTime, UdpMisc::Clock());
            if (portElapsed >= params.portAliveDelay)
            {
                m_lastPortAliveTime = UdpMisc::Clock();
                m_manager->SendPortAlive(m_ip, m_port);
                portElapsed = 0;
            }
            nextSchedule = udpMin(nextSchedule, params.portAliveDelay - portElapsed);
        }

        // disconnect pending: wait for the channels to drain or the flush timeout
        if (m_status == cStatusDisconnectPending)
        {
            const int timeLeft = m_disconnectFlushTimeout - UdpMisc::ClockElapsed(m_disconnectFlushStamp, UdpMisc::Clock());
            int pending = 0;
            for (const auto &r : m_reliable)
                if (r)
                    pending += r->OverflowBytes();
            if (timeLeft < 0 || pending == 0)
            {
                InternalDisconnect(0, m_disconnectReason);
                return;
            }
            nextSchedule = udpMin(nextSchedule, timeLeft);
        }

        // no data timeout
        if (m_noDataTimeout > 0)
        {
            const int lrt = UdpMisc::ClockElapsed(m_lastReceiveTime, UdpMisc::Clock());
            if (m_noDataTimeout <= lrt)
            {
                InternalDisconnect(0, cDisconnectReasonTimeout);
                return;
            }
            nextSchedule = udpMin(nextSchedule, m_noDataTimeout - lrt);
        }
    }

    if (m_attached)
    {
        if (nextSchedule < 0)
            nextSchedule = 0;
        // priority = max(Clock + nextSchedule + 5, manager->mPriorityQueueProcessingStamp)
        m_nextGiveTime = std::max<int64_t>(UdpMisc::Clock() + nextSchedule + 5, m_manager->PriorityQueueProcessingStamp());
    }
}
