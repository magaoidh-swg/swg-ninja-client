// UdpReliableChannel.cpp -- see UdpReliableChannel.h.
#include "UdpReliableChannel.h"

#include "UdpMisc.h"

#include <algorithm>
#include <cstring>

namespace
{
    const int cMaxReadyQueue = 10000; // PhysicalPacket *readyQueue[10000] on GiveTime's stack (0x9C40 bytes)
    const int cMaxOutstandingPacketsCap = 30000; // 0x7530, clamp in the ctor

    inline int udpMin(int a, int b) { return a < b ? a : b; }
    inline int udpMax(int a, int b) { return a > b ? a : b; }
}

UdpReliableChannel::UdpReliableChannel(int channelNumber, IUdpReliableOwner *owner, const UdpReliableConfig &config)
    : m_owner(owner), m_config(config), m_channelNumber(channelNumber)
{
    m_config.maxOutstandingPackets = udpMin(m_config.maxOutstandingPackets, cMaxOutstandingPacketsCap);
    if (m_config.maxOutstandingPackets < 1) // the original would divide by zero later
        m_config.maxOutstandingPackets = 1;
    if (m_config.maxInstandingPackets < 1)
        m_config.maxInstandingPackets = 1;

    m_averagePingTime = 800;
    m_trickleLastSend = 0;

    int fragmentSize = m_config.fragmentSize;
    if (fragmentSize == 0 || owner->ConnectionMaxRawPacketSize() < fragmentSize)
        fragmentSize = owner->ConnectionMaxRawPacketSize();
    // ((fragmentSize - encryptExpansion) - crcBytes) - 4
    m_maxDataBytes = ((fragmentSize - owner->ConnectionEncryptExpansionBytes()) - owner->ConnectionCrcBytes()) - cUdpPacketReliableSize;
    if (m_config.trickleSize != 0)
        m_maxDataBytes = udpMin(m_maxDataBytes, m_config.trickleSize);
    if (m_maxDataBytes < 1) // the original asserts "fragment size/max-raw-packet-size set too small"
        m_maxDataBytes = 1;

    m_maxCoalesceAttemptBytes = -1;
    if (m_config.coalesce)
        m_maxCoalesceAttemptBytes = m_maxDataBytes - 5; // 2 bytes group header + 3 bytes length

    m_congestionWindowMinimum = udpMax(m_config.congestionWindowMinimum, m_maxDataBytes);
    m_congestionWindowStart = udpMin(4 * m_maxDataBytes, udpMax(2 * m_maxDataBytes, 4380));
    m_congestionWindowStart = udpMax(m_congestionWindowStart, m_congestionWindowMinimum);
    m_congestionWindowSize = m_congestionWindowStart;
    m_congestionWindowLargest = m_congestionWindowStart;
    m_congestionSlowStartThreshhold = udpMin(m_config.maxOutstandingPackets * m_maxDataBytes, m_config.maxOutstandingBytes);

    m_physicalPackets.resize((size_t)m_config.maxOutstandingPackets);
    m_reliableIncoming.resize((size_t)m_config.maxInstandingPackets);
}

UdpReliableChannel::~UdpReliableChannel() = default;

// ------------------------------------------------------------------------------------------------------- sending
void UdpReliableChannel::Send(const uint8_t *data, int dataLen, const uint8_t *data2, int dataLen2)
{
    if (m_logicalPacketsQueued == 0)
    {
        // adding to a previously empty logical queue: take time at the next opportunity
        m_nextNeedTime = 0;
        m_owner->ScheduleTimeNow();
    }

    if (m_maxCoalesceAttemptBytes < dataLen + dataLen2)
    {
        FlushCoalesce();
        Packet packet = std::make_shared<std::vector<uint8_t>>();
        packet->reserve((size_t)(dataLen + dataLen2));
        if (data && dataLen > 0) packet->insert(packet->end(), data, data + dataLen);
        if (data2 && dataLen2 > 0) packet->insert(packet->end(), data2, data2 + dataLen2);
        QueueLogicalPacket(packet);
    }
    else
        SendCoalesce(data, dataLen, data2, dataLen2);

    if (m_config.processOnSend)
        GiveTime();
}

void UdpReliableChannel::FlushCoalesce()
{
    if (!m_coalesceActive)
        return;
    if (m_coalesceCount == 1)
    {
        // a group holding a single packet is queued as that plain packet
        uint32_t len = 0;
        const size_t skip = UdpMisc::GetVariableValue(m_coalesceBuffer.data() + 2, &len);
        const uint8_t *first = m_coalesceBuffer.data() + 2 + skip;
        QueueLogicalPacket(std::make_shared<std::vector<uint8_t>>(first, first + len));
    }
    else
        QueueLogicalPacket(std::make_shared<std::vector<uint8_t>>(m_coalesceBuffer));
    m_coalesceActive = false;
    m_coalesceBuffer.clear();
}

void UdpReliableChannel::SendCoalesce(const uint8_t *data, int dataLen, const uint8_t *data2, int dataLen2)
{
    const int totalLen = dataLen + dataLen2;
    while (m_coalesceActive)
    {
        if (totalLen + 3 <= m_maxDataBytes - (int)m_coalesceBuffer.size())
            break;
        FlushCoalesce();
    }
    if (!m_coalesceActive)
    {
        m_coalesceActive = true;
        m_coalesceBuffer.clear();
        m_coalesceBuffer.reserve((size_t)m_maxDataBytes);
        m_coalesceBuffer.push_back(0x00);
        m_coalesceBuffer.push_back(cUdpPacketGroup);
        m_coalesceCount = 0;
    }
    ++m_coalesceCount;
    uint8_t var[7];
    const size_t n = UdpMisc::PutVariableValue(var, (uint32_t)totalLen);
    m_coalesceBuffer.insert(m_coalesceBuffer.end(), var, var + n);
    if (data)
        m_coalesceBuffer.insert(m_coalesceBuffer.end(), data, data + dataLen);
    else
        m_coalesceBuffer.resize(m_coalesceBuffer.size() + (size_t)dataLen, 0);
    if (data2)
        m_coalesceBuffer.insert(m_coalesceBuffer.end(), data2, data2 + dataLen2);
    else
        m_coalesceBuffer.resize(m_coalesceBuffer.size() + (size_t)dataLen2, 0);
}

void UdpReliableChannel::QueueLogicalPacket(const Packet &packet)
{
    ++m_logicalPacketsQueued;
    m_logicalBytesQueued += (int)packet->size();
    m_logical.push_back(packet);
}

bool UdpReliableChannel::PullDown(int windowSpaceLeft)
{
    bool pulledDown = false;
    int physicalCount = (int)(m_reliableOutgoingId - m_reliableOutgoingPendingId);
    if (windowSpaceLeft < 1)
        return false;
    do
    {
        if (m_config.maxOutstandingPackets <= physicalCount)
            return pulledDown;
        if (m_logical.empty())
        {
            FlushCoalesce();
            if (m_logical.empty())
                return pulledDown;
        }

        PhysicalPacket &entry = m_physicalPackets[(size_t)(m_reliableOutgoingId % m_config.maxOutstandingPackets)];
        entry.parent = m_logical.front();
        entry.firstTimeStamp = 0;
        entry.lastTimeStamp = 0;

        const int dataLen = (int)entry.parent->size();
        const int bytesLeft = dataLen - m_fragmentNextPos;
        int bytesToSend = udpMin(bytesLeft, m_maxDataBytes);
        entry.dataOffset = m_fragmentNextPos;
        entry.inUse = true;
        if (bytesToSend != dataLen && m_fragmentNextPos == 0)
            bytesToSend -= 4; // the first fragment carries the 32-bit total length
        entry.dataLen = bytesToSend;
        m_reliableOutgoingBytes += bytesToSend;

        if (bytesToSend == bytesLeft)
        {
            m_fragmentNextPos = 0;
            --m_logicalPacketsQueued;
            m_logical.pop_front();
        }
        else
            m_fragmentNextPos += bytesToSend;

        m_logicalBytesQueued -= bytesToSend;
        ++m_reliableOutgoingId;
        ++physicalCount;
        windowSpaceLeft -= bytesToSend;
        pulledDown = true;
    } while (windowSpaceLeft > 0);
    return true;
}

int UdpReliableChannel::GiveTime()
{
    uint8_t buf[256];

    const int64_t hotClock = UdpMisc::Clock();

    if (hotClock < m_nextNeedTime)
        return UdpMisc::ClockElapsed(hotClock, m_nextNeedTime);

    if (m_config.trickleRate > 0)
    {
        const int nextAllowedSendTime = m_config.trickleRate - UdpMisc::ClockElapsed(m_trickleLastSend, hotClock);
        if (nextAllowedSendTime > 0)
            return nextAllowedSendTime;
    }

    int optimalResendDelay = (m_config.resendDelayPercent * m_averagePingTime) / 100 + m_config.resendDelayAdjust;
    optimalResendDelay = udpMin(m_config.resendDelayCap, optimalResendDelay);

    m_maxxedOutCurrentWindow = false;
    int outstandingNextSendTime = 600000; // 10 * 60000

    if (m_reliableOutgoingPendingId < m_reliableOutgoingId || !m_logical.empty() || m_coalesceActive)
    {
        // anything older than this needs to be (re)sent
        const int64_t oldestResendTime = std::max<int64_t>(hotClock - optimalResendDelay, m_lastTimeStampAcknowledged);

        int useMaxOutstandingBytes = udpMin(m_config.maxOutstandingBytes, m_congestionWindowSize);
        int outstandingBytes = 0;
        std::vector<PhysicalPacket *> readyQueue;
        readyQueue.reserve(64);

        int windowSpaceLeft = useMaxOutstandingBytes;
        for (int64_t i = m_reliableOutgoingPendingId; i <= m_reliableOutgoingId; ++i)
        {
            if (i == m_reliableOutgoingId)
            {
                if (!PullDown(windowSpaceLeft))
                    break;
            }
            PhysicalPacket *entry = &m_physicalPackets[(size_t)(i % m_config.maxOutstandingPackets)];
            if (entry->inUse)
            {
                windowSpaceLeft -= entry->dataLen;
                if (entry->lastTimeStamp < oldestResendTime)
                {
                    if ((int)readyQueue.size() < cMaxReadyQueue)
                        readyQueue.push_back(entry);
                }
                else
                {
                    outstandingBytes += entry->dataLen;
                    outstandingNextSendTime = udpMin(outstandingNextSendTime, optimalResendDelay - UdpMisc::ClockElapsed(entry->lastTimeStamp, hotClock));
                }
                if (entry->firstTimeStamp == 0 && windowSpaceLeft <= 0)
                    break;
            }
        }

        // send ready entries until the congestion/outstanding limit is reached
        int trickleSent = 0;
        const int pendingIndex = (int)(m_reliableOutgoingPendingId % m_config.maxOutstandingPackets);
        size_t readyWalk = 0;
        while (readyWalk < readyQueue.size() && outstandingBytes < useMaxOutstandingBytes)
        {
            PhysicalPacket *entry = readyQueue[readyWalk++];
            const uint8_t *parentBase = entry->parent->data();

            const bool fragment = entry->dataOffset != 0 || entry->dataLen != (int)entry->parent->size();

            const int entryIndex = (int)(entry - m_physicalPackets.data());
            const int64_t reliableId = m_reliableOutgoingPendingId +
                                       (entryIndex >= pendingIndex ? entryIndex - pendingIndex
                                                                   : (m_config.maxOutstandingPackets - pendingIndex) + entryIndex);

            uint8_t *bufPtr = buf;
            *bufPtr++ = 0;
            *bufPtr++ = (uint8_t)((fragment ? cUdpPacketFragment1 : cUdpPacketReliable1) + m_channelNumber);
            UdpMisc::PutValue16(bufPtr, (uint16_t)(reliableId & 0xFFFF));
            bufPtr += 2;
            if (fragment && entry->dataOffset == 0)
            {
                UdpMisc::PutValue32(bufPtr, (uint32_t)entry->parent->size());
                bufPtr += 4;
            }
            m_owner->BufferedSend(buf, (int)(bufPtr - buf), parentBase + entry->dataOffset, entry->dataLen);

            if (entry->firstTimeStamp == 0)
                entry->firstTimeStamp = hotClock;
            else
            {
                // retransmission: give up when the oldest unacknowledged data is too old
                const int oldestTimeout = m_owner->OldestUnacknowledgedTimeout();
                if (oldestTimeout > 0)
                {
                    const int age = UdpMisc::ClockElapsed(entry->firstTimeStamp, hotClock);
                    if (age > oldestTimeout)
                    {
                        m_owner->InternalDisconnect(0, cDisconnectReasonUnacknowledgedTimeout);
                        return 0;
                    }
                }

                if (!(m_lastTimeStampAcknowledged <= entry->lastTimeStamp))
                {
                    // resent because a later packet was acknowledged first (Reno fast recovery)
                    m_congestionWindowSize = (m_congestionWindowSize * 2) / 3;
                    m_congestionWindowSize = udpMax(m_congestionWindowMinimum, m_congestionWindowSize);
                    m_congestionSlowStartThreshhold = m_congestionWindowSize;
                    useMaxOutstandingBytes = udpMin(m_config.maxOutstandingBytes, m_congestionWindowSize);
                    ++m_statResentPacketsAccelerated;
                    m_owner->OnChannelStat(IUdpReliableOwner::cStatResentPacketAccelerated);
                }
                else
                {
                    // resent because the ack timed out (Tahoe)
                    m_congestionSlowStartThreshhold = udpMax(m_maxDataBytes * 2, outstandingBytes / 2);
                    m_congestionWindowSize = m_congestionWindowStart;
                    useMaxOutstandingBytes = udpMin(m_config.maxOutstandingBytes, m_congestionWindowSize);
                    m_averagePingTime += 100;
                    m_averagePingTime = udpMin(m_config.resendDelayCap, m_averagePingTime);
                    ++m_statResentPacketsTimedOut;
                    m_owner->OnChannelStat(IUdpReliableOwner::cStatResentPacketTimedOut);
                }
            }

            entry->lastTimeStamp = hotClock;
            outstandingNextSendTime = udpMin(outstandingNextSendTime, optimalResendDelay);
            outstandingBytes += entry->dataLen;
            m_trickleLastSend = hotClock;
            trickleSent += entry->dataLen;

            if (m_config.trickleSize != 0 && trickleSent >= m_config.trickleSize)
                break;
        }

        if (outstandingBytes >= useMaxOutstandingBytes)
            m_maxxedOutCurrentWindow = true;
    }
    else
    {
        // pipe is empty: reset the congestion window
        m_congestionWindowSize = m_congestionWindowStart;
        m_congestionSlowStartThreshhold = m_congestionWindowLargest;
    }

    int nextAllowedSendTime = m_config.trickleRate - UdpMisc::ClockElapsed(m_trickleLastSend, hotClock);
    nextAllowedSendTime = udpMax(0, udpMax(nextAllowedSendTime, outstandingNextSendTime));
    m_nextNeedTime = hotClock + nextAllowedSendTime;
    return nextAllowedSendTime;
}

void UdpReliableChannel::GetChannelStatus(UdpChannelStatus *s) const
{
    int coalesceBytes = 0;
    if (m_coalesceActive)
        coalesceBytes = (int)m_coalesceBuffer.size();
    s->totalPendingBytes = m_logicalBytesQueued + m_reliableOutgoingBytes + coalesceBytes;
    s->queuedPackets = m_logicalPacketsQueued;
    s->queuedBytes = m_logicalBytesQueued;
    s->incomingLargeTotal = (int)m_bigDataTargetLen;
    s->incomingLargeSoFar = m_bigDataLen;
    s->duplicatePacketsReceived = m_statDuplicatePacketsReceived;
    s->resentPacketsAccelerated = m_statResentPacketsAccelerated;
    s->resentPacketsTimedOut = m_statResentPacketsTimedOut;
    s->congestionSlowStartThreshhold = m_congestionSlowStartThreshhold;
    s->congestionWindowSize = m_congestionWindowSize;
    s->ackAveragePing = m_averagePingTime;
    s->oldestUnacknowledgedAge = 0;

    if (m_reliableOutgoingPendingId < m_reliableOutgoingId)
    {
        const PhysicalPacket &entry = m_physicalPackets[(size_t)(m_reliableOutgoingPendingId % m_config.maxOutstandingPackets)];
        if (entry.firstTimeStamp != 0)
            s->oldestUnacknowledgedAge = UdpMisc::ClockElapsed(entry.firstTimeStamp, UdpMisc::Clock());
    }
}

int64_t UdpReliableChannel::QueuedBytes() const
{
    UdpChannelStatus s;
    GetChannelStatus(&s);
    return s.totalPendingBytes;
}

bool UdpReliableChannel::IsIdle() const
{
    return m_logical.empty() && !m_coalesceActive && m_reliableOutgoingPendingId == m_reliableOutgoingId && !m_bigActive;
}

// ------------------------------------------------------------------------------------------------------- acks
int64_t UdpReliableChannel::GetReliableOutgoingId(uint16_t stamp) const
{
    int64_t id = (int64_t)(((uint64_t)m_reliableOutgoingId & ~(uint64_t)0xFFFF) | stamp);
    if (m_reliableOutgoingId < id)
        id -= 0x10000;
    return id;
}

// case 0x11..0x14 of ProcessCookedPacket: expand the stamp against the outgoing id, then Ack
void UdpReliableChannel::AckPacket(const uint8_t *data, int dataLen)
{
    if (dataLen < 4)
        return;
    Ack(GetReliableOutgoingId(UdpMisc::GetValue16(data + 2)));
}

void UdpReliableChannel::AckAllPacket(const uint8_t *data, int dataLen)
{
    if (dataLen < 4)
        return;
    const int64_t reliableId = GetReliableOutgoingId(UdpMisc::GetValue16(data + 2));
    if (m_reliableOutgoingPendingId > reliableId)
    {
        // everything up to the ack-all address was acknowledged already: a resend was unnecessary, slow the resend timing
        m_averagePingTime += 400;
        m_averagePingTime = udpMin(m_config.resendDelayCap, m_averagePingTime);
    }
    for (int64_t i = m_reliableOutgoingPendingId; i <= reliableId; ++i)
        Ack(i);
}

void UdpReliableChannel::Ack(int64_t reliableId)
{
    if (!(reliableId >= m_reliableOutgoingPendingId && reliableId < m_reliableOutgoingId))
        return;
    PhysicalPacket &entry = m_physicalPackets[(size_t)(reliableId % m_config.maxOutstandingPackets)];
    if (!entry.inUse)
        return; // already acknowledged (e.g. covered by an ack-all)

    m_nextNeedTime = 0; // something got acked: take time at the next opportunity

    if (m_maxxedOutCurrentWindow)
    {
        if (m_congestionWindowSize < m_congestionSlowStartThreshhold)
            m_congestionWindowSize += m_maxDataBytes; // slow start
        else
            m_congestionWindowSize += udpMax(1, (m_maxDataBytes * m_maxDataBytes) / m_congestionWindowSize); // congestion avoidance
        m_congestionWindowLargest = udpMax(m_congestionWindowLargest, m_congestionWindowSize);
    }

    if (entry.lastTimeStamp == entry.firstTimeStamp)
    {
        // sent exactly once: round-trip sample, moving average weighted 1/4
        const int thisPingTime = UdpMisc::ClockElapsed(entry.firstTimeStamp, UdpMisc::Clock());
        m_averagePingTime = (m_averagePingTime * 3 + thisPingTime) / 4;
    }

    m_lastTimeStampAcknowledged = entry.firstTimeStamp;

    m_reliableOutgoingBytes -= entry.dataLen;
    entry.dataLen = 0;
    entry.inUse = false;
    entry.parent.reset();

    while (m_reliableOutgoingPendingId < m_reliableOutgoingId)
    {
        if (m_physicalPackets[(size_t)(m_reliableOutgoingPendingId % m_config.maxOutstandingPackets)].inUse)
            break;
        ++m_reliableOutgoingPendingId;
    }
}

// ------------------------------------------------------------------------------------------------------- receiving
int64_t UdpReliableChannel::GetReliableIncomingId(uint16_t stamp) const
{
    // replace the low 16 bits, then correct by +-0x10000 when outside +-30000 of the expected id
    const int64_t incoming = m_reliableIncomingId;
    int64_t id = (int64_t)(((uint64_t)incoming & ~(uint64_t)0xFFFF) | stamp);
    if (id < incoming - cUdpSequenceWindow)
        id += 0x10000;
    if (id > incoming + cUdpSequenceWindow)
        id -= 0x10000;
    return id;
}

void UdpReliableChannel::ReliablePacket(const uint8_t *data, int dataLen)
{
    uint8_t buf[256];

    if (dataLen <= cUdpPacketReliableSize)
    {
        m_owner->CallbackCorruptPacket(data, dataLen, 2);
        return;
    }

    const int packetType = data[1];
    const int64_t reliableId = GetReliableIncomingId(UdpMisc::GetValue16(data + 2));

    if (reliableId >= m_reliableIncomingId + m_config.maxInstandingPackets)
        return; // no buffer space: pretend the packet was lost

    if (reliableId >= m_reliableIncomingId)
    {
        const int mode = (packetType - cUdpPacketReliable1) / cUdpReliableChannelCount;

        if (m_reliableIncomingId == reliableId)
        {
            ProcessPacket(mode, data + cUdpPacketReliableSize, dataLen - cUdpPacketReliableSize);
            ++m_reliableIncomingId;

            // deliver the packets that were waiting behind it
            for (;;)
            {
                IncomingQueueEntry &slot = m_reliableIncoming[(size_t)(m_reliableIncomingId % m_config.maxInstandingPackets)];
                if (!slot.packet)
                    break;
                Packet packet = slot.packet;
                const int slotMode = slot.mode;
                if (slotMode != cModeDelivered)
                    ProcessPacket(slotMode, packet->data(), (int)packet->size());
                // ProcessPacket may re-enter this channel; re-fetch the slot by index before clearing it
                m_reliableIncoming[(size_t)(m_reliableIncomingId % m_config.maxInstandingPackets)].packet.reset();
                ++m_reliableIncomingId;
            }
        }
        else
        {
            IncomingQueueEntry &slot = m_reliableIncoming[(size_t)(reliableId % m_config.maxInstandingPackets)];
            if (!slot.packet)
            {
                slot.mode = mode;
                slot.packet = std::make_shared<std::vector<uint8_t>>(data + cUdpPacketReliableSize, data + dataLen);
                m_owner->OnChannelStat(IUdpReliableOwner::cStatOutOfOrderPacketReceived);
                // out-of-order delivery: hand non-fragment packets to the application immediately and remember they were delivered
                if (mode == cModeReliable && m_config.outOfOrder)
                {
                    ProcessPacket(cModeReliable, slot.packet->data(), (int)slot.packet->size());
                    slot.mode = cModeDelivered;
                }
            }
            else
            {
                ++m_statDuplicatePacketsReceived;
                m_owner->OnChannelStat(IUdpReliableOwner::cStatDuplicatePacketReceived);
            }
        }
    }
    else
    {
        ++m_statDuplicatePacketsReceived;
        m_owner->OnChannelStat(IUdpReliableOwner::cStatDuplicatePacketReceived);
    }

    uint8_t *bufPtr = buf;
    *bufPtr++ = 0;
    if (m_reliableIncomingId > reliableId)
    {
        // ack everything up to the head of the chain (the stamp is the next one wanted, minus one)
        *bufPtr++ = (uint8_t)(cUdpPacketAckAll1 + m_channelNumber);
        UdpMisc::PutValue16(bufPtr, (uint16_t)((m_reliableIncomingId - 1) & 0xFFFF));
        bufPtr += 2;
    }
    else
    {
        // a simple ack for this packet only
        *bufPtr++ = (uint8_t)(cUdpPacketAck1 + m_channelNumber);
        UdpMisc::PutValue16(bufPtr, (uint16_t)(reliableId & 0xFFFF));
        bufPtr += 2;
        m_bufferedAckPtr = nullptr; // a selective ack never replaces a buffered one
    }

    if (m_bufferedAckPtr != nullptr && m_config.ackDeduping)
        std::memcpy(m_bufferedAckPtr, buf, (size_t)(bufPtr - buf));
    else
        m_bufferedAckPtr = m_owner->BufferedSend(buf, (int)(bufPtr - buf), nullptr, 0);
}

void UdpReliableChannel::ProcessPacket(int mode, const uint8_t *data, int dataLen)
{
    if (mode == cModeReliable)
    {
        m_owner->ProcessCookedPacket(data, dataLen);
        return;
    }
    if (mode != cModeFragment)
        return;

    if (!m_bigActive)
    {
        if (dataLen < 4)
        {
            // the original reads a 32-bit length from the packet without checking
            m_owner->CallbackCorruptPacket(data, dataLen, 2);
            return;
        }
        m_bigDataTargetLen = UdpMisc::GetValue32(data);
        // the total length is peer-controlled: do not pre-allocate it blindly (the original calls operator new(len))
        m_bigData.clear();
        m_bigData.reserve(std::min<size_t>(m_bigDataTargetLen, 64 * 1024));
        m_bigDataLen = 0;
        m_bigActive = true;
        data += 4;
        dataLen -= 4;
    }

    const int64_t safetyMax = std::min<int64_t>((int64_t)m_bigDataTargetLen - m_bigDataLen, dataLen);
    if (safetyMax != dataLen)
    {
        // the original throws a C++ exception (UdpLibraryException, type info) that nothing catches
        // i.e. the process dies. The reconstruction drops the reassembly and reports corruption instead.
        m_bigActive = false;
        m_bigData.clear();
        m_bigDataLen = 0;
        m_bigDataTargetLen = 0;
        m_owner->CallbackCorruptPacket(data, dataLen, 5);
        return;
    }
    m_bigData.insert(m_bigData.end(), data, data + dataLen);
    m_bigDataLen += dataLen;

    if (m_bigDataTargetLen == (uint32_t)m_bigDataLen)
    {
        std::vector<uint8_t> whole;
        whole.swap(m_bigData);
        m_bigActive = false;
        m_bigDataLen = 0;
        m_bigDataTargetLen = 0;
        m_owner->ProcessCookedPacket(whole.data(), (int)whole.size());
    }
}
