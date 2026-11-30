// UdpReliableChannel.h -- one of the 4 reliable channels of a UdpConnection (the client uses channel 0 = Reliable1,
// wire types 0x09 data / 0x0D fragment / 0x11 ack / 0x15 ack-all).
//
// The channel code follows the original routine by routine.
//
// Object layout of the original (0xD8 bytes, operator new(0xD8)):
//   +0x00 UdpReliableConfig copy (11 dwords): maxOutstandingBytes, maxOutstandingPackets (clamped to 30000), maxInstandingPackets,
//         fragmentSize, trickleSize, trickleRate, resendDelayAdjust, resendDelayPercent, resendDelayCap,
//         congestionWindowMinimum, then bytes outOfOrder(+0x28) processOnSend(+0x29) coalesce(+0x2A) ackDeduping(+0x2B)
//   +0x2C connection*  +0x30 lastTimeStampAcknowledged(i64)  +0x38 trickleLastSend(i64)  +0x40 nextNeedTime(i64)
//   +0x48 channelNumber  +0x50 reliableOutgoingId(i64)  +0x58 reliableOutgoingPendingId(i64)  +0x60 reliableOutgoingBytes
//   +0x64 logicalBytesQueued  +0x68 logicalPacketsQueued  +0x6C bigDataPtr  +0x70 bigDataLen  +0x74 bigDataTargetLen
//   +0x78 averagePingTime  +0x7C maxDataBytes  +0x80 fragmentNextPos  +0x84 physicalPackets[] (0x20 bytes each)
//   +0x88 logicalRoot  +0x8C logicalEnd  +0x90 congestionWindowStart  +0x94 congestionWindowSize
//   +0x98 congestionWindowLargest  +0x9C congestionSlowStartThreshhold  +0xA0 congestionWindowMinimum
//   +0xA4 maxxedOutCurrentWindow  +0xA8 reliableIncomingId(i64)  +0xB0 reliableIncoming[] (8 bytes each)
//   +0xB4 coalescePacket  +0xB8 coalesceStartPtr  +0xBC coalesceEndPtr  +0xC0 coalesceCount  +0xC4 maxCoalesceAttemptBytes
//   +0xC8 bufferedAckPtr  +0xCC statDuplicatePacketsReceived  +0xD0 statResentPacketsAccelerated  +0xD4 statResentPacketsTimedOut
//
#ifndef SWG_NETWORK_UDPRELIABLECHANNEL_H
#define SWG_NETWORK_UDPRELIABLECHANNEL_H

#include "UdpLibrary.h"

#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

// What the channel needs from its connection (the original reaches into the UdpConnection/UdpManager objects directly).
class IUdpReliableOwner
{
public:
    virtual ~IUdpReliableOwner() {}
    virtual int ConnectionMaxRawPacketSize() const = 0;      // conn+0x12C
    virtual int ConnectionCrcBytes() const = 0;              // conn+0x120
    virtual int ConnectionEncryptExpansionBytes() const = 0; // conn+0x194
    virtual int OldestUnacknowledgedTimeout() const = 0;     // manager+0x30
    // UdpConnection::BufferedSend: returns the address of the buffered copy inside the multi buffer when the
    // packet was appended to it (so the channel can later overwrite a buffered ack in place), else nullptr.
    virtual uint8_t *BufferedSend(const uint8_t *data, int dataLen, const uint8_t *data2, int dataLen2) = 0;
    virtual void ProcessCookedPacket(const uint8_t *data, int dataLen) = 0;
    virtual void CallbackCorruptPacket(const uint8_t *data, int dataLen, int reason) = 0;
    virtual void InternalDisconnect(int flushTimeout, int reason) = 0;
    virtual void ScheduleTimeNow() = 0;                                                   // the priority-queue re-insert in Send
    // statistics kept by the connection and the manager as well
    enum Stat { cStatDuplicatePacketReceived, cStatResentPacketAccelerated, cStatResentPacketTimedOut,
                cStatOutOfOrderPacketReceived /* a counter of this implementation (the original keeps none) */ };
    virtual void OnChannelStat(Stat stat) = 0;
};

class UdpReliableChannel
{
public:
    UdpReliableChannel(int channelNumber, IUdpReliableOwner *owner, const UdpReliableConfig &config);
    ~UdpReliableChannel();

    // data2 (optional) is appended to data when the logical packet is built.
    void Send(const uint8_t *data, int dataLen, const uint8_t *data2 = nullptr, int dataLen2 = 0);
    void ReliablePacket(const uint8_t *data, int dataLen);  // incoming 00 09..10 (full cooked packet)
    void AckPacket(const uint8_t *data, int dataLen);       // 00 11..14 handler body of ProcessCookedPacket
    void AckAllPacket(const uint8_t *data, int dataLen);
    int GiveTime();                                         // returns ms until it wants time again
    void GetChannelStatus(UdpChannelStatus *status) const;
    void FlushCoalesce();
    // UdpConnection::FlushMultiBuffer clears every channel's buffered-ack pointer (channel+0xC8 = 0)
    void ClearBufferedAck() { m_bufferedAckPtr = nullptr; }

    int GetMaxDataBytes() const { return m_maxDataBytes; }
    int GetAveragePing() const { return m_averagePingTime; }
    // sum used by GiveTime's reliableOverflowBytes check: logicalBytesQueued + reliableOutgoingBytes
    int OverflowBytes() const { return m_logicalBytesQueued + m_reliableOutgoingBytes; }
    int64_t QueuedBytes() const;                            // GetChannelStatus.totalPendingBytes
    bool IsIdle() const;                                    // nothing queued/outstanding/coalescing/under reassembly
    int64_t ReliableOutgoingId() const { return m_reliableOutgoingId; }
    int64_t ReliableOutgoingPendingId() const { return m_reliableOutgoingPendingId; }
    int64_t ReliableIncomingId() const { return m_reliableIncomingId; }
    int CongestionWindowSize() const { return m_congestionWindowSize; }
    int CongestionSlowStartThreshhold() const { return m_congestionSlowStartThreshhold; }
    int CongestionWindowStart() const { return m_congestionWindowStart; }
    int CongestionWindowMinimum() const { return m_congestionWindowMinimum; }
    int64_t NextNeedTime() const { return m_nextNeedTime; }
    bool MaxxedOutCurrentWindow() const { return m_maxxedOutCurrentWindow; }
    int64_t LastTimeStampAcknowledged() const { return m_lastTimeStampAcknowledged; }
    int CongestionWindowLargest() const { return m_congestionWindowLargest; }
    int LogicalBytesQueued() const { return m_logicalBytesQueued; }
    int LogicalPacketsQueued() const { return m_logicalPacketsQueued; }
    int ReliableOutgoingBytes() const { return m_reliableOutgoingBytes; }
    int MaxCoalesceAttemptBytes() const { return m_maxCoalesceAttemptBytes; }
    int CoalesceCount() const { return m_coalesceActive ? m_coalesceCount : 0; }

private:
    typedef std::shared_ptr<std::vector<uint8_t>> Packet; // LogicalPacket

    struct PhysicalPacket          // 0x20 bytes in the original
    {
        int64_t firstTimeStamp = 0;
        int64_t lastTimeStamp = 0;
        Packet parent;             // +0x10
        int dataOffset = 0;        // dataPtr - parent data
        bool inUse = false;        // dataPtr != NULL (cleared when acked)
        int dataLen = 0;           // +0x18
    };
    struct IncomingQueueEntry      // 8 bytes: packet + mode
    {
        Packet packet;
        int mode = 0;              // 0 reliable, 1 fragment, 2 already delivered
    };
    enum { cModeReliable = 0, cModeFragment = 1, cModeDelivered = 2 };

    void SendCoalesce(const uint8_t *data, int dataLen, const uint8_t *data2, int dataLen2);
    void QueueLogicalPacket(const Packet &packet);
    bool PullDown(int windowSpaceLeft);
    void Ack(int64_t reliableId);
    void ProcessPacket(int mode, const uint8_t *data, int dataLen);
    int64_t GetReliableIncomingId(uint16_t stamp) const;
    int64_t GetReliableOutgoingId(uint16_t stamp) const;

    IUdpReliableOwner *m_owner;
    UdpReliableConfig m_config;
    int m_channelNumber;

    int64_t m_lastTimeStampAcknowledged = 0;
    int64_t m_trickleLastSend = 0;
    int64_t m_nextNeedTime = 0;
    int64_t m_reliableOutgoingId = 0;
    int64_t m_reliableOutgoingPendingId = 0;
    int m_reliableOutgoingBytes = 0;
    int m_logicalBytesQueued = 0;
    int m_logicalPacketsQueued = 0;
    std::vector<uint8_t> m_bigData;
    bool m_bigActive = false;
    int m_bigDataLen = 0;
    uint32_t m_bigDataTargetLen = 0;
    int m_averagePingTime = 800;
    int m_maxDataBytes = 0;
    int m_fragmentNextPos = 0;
    std::vector<PhysicalPacket> m_physicalPackets;
    std::deque<Packet> m_logical;                  // logicalRoot..logicalEnd
    int m_congestionWindowStart = 0;
    int m_congestionWindowSize = 0;
    int m_congestionWindowLargest = 0;
    int m_congestionSlowStartThreshhold = 0;
    int m_congestionWindowMinimum = 0;
    bool m_maxxedOutCurrentWindow = false;
    int64_t m_reliableIncomingId = 0;
    std::vector<IncomingQueueEntry> m_reliableIncoming;
    bool m_coalesceActive = false;                 // coalescePacket != NULL
    std::vector<uint8_t> m_coalesceBuffer;         // coalesceStartPtr..coalesceEndPtr (size == bytes written)
    int m_coalesceCount = 0;
    int m_maxCoalesceAttemptBytes = -1;
    uint8_t *m_bufferedAckPtr = nullptr;
    int m_statDuplicatePacketsReceived = 0;
    int m_statResentPacketsAccelerated = 0;
    int m_statResentPacketsTimedOut = 0;
};

#endif
