// UdpConnection.h -- one SOE session (client side; minimal server role for loopback tests).
//
// The connection code follows the original function by function.  What each function does:
//   ctor (client)  UdpConnection(manager, ip, port, timeout): InitCommon, random connect code
//                                     (rand << 16 | rand), registers with the manager and gives itself time at once,
//                                     which sends the first Connect packet.
//   ctor (accepted)  server role: status = Connected, params copied from the manager (crcBytes, encryptMethod[2],
//                                     maxRawPacketSize), encryptCode = rand() << 16 | rand(), connect code taken from the 00 01 packet,
//                                     SetupEncryptModel, then the connect packet is run through ProcessRawPacket (which answers with the Confirm).
//   InitCommon  all timers 0 (lastSendTime = 0 so the first GiveTime sends at once; lastClockSyncTime = 0 so the
//                                     first sync is sent right after the Confirm), lastReceive/connectStart = Clock, multi buffer = new byte[Params.maxRawPacketSize]
//   InternalDisconnect  flushTimeout > 0 (and status != Negotiating) -> FlushMultiBuffer, status = DisconnectPending until
//                                     the channels are empty or the flush timeout expires (GiveTime); otherwise: terminate packet when not silent and
//                                     status is Connected/DisconnectPending, unregister from the manager, status = Disconnected, handler->OnTerminated
//   SendTerminatePacket  00 05 | connectCode BE32 | reason BE16 via PhysicalSend
//   SetSilentDisconnect  flag +0x109
//   Send(channel,..)  only while Connected and len != 0; a packet starting with 0x00 is zero-escaped (00 + data) on EVERY channel
//   InternalSend  oversize unreliable packets (> maxRaw - expansion - crc, minus 4 for ordered) are promoted to Reliable1
//                                     Unreliable -> BufferedSend, UnreliableUnbuffered -> PhysicalSend, Ordered/OrderedUnbuffered -> "00 1B stampBE16"
//                                     + data (stamp = ++counter at +0x164), Reliable1..4 (4..7) -> UdpReliableChannel::Send (channel created on demand)
//   GetChannelStatus  zeroes 12 ints; channels 4..7 only
//   ProcessRawPacket  see UdpCodec.h; resets the unreachable/ICMP timers, stamps lastReceive, ignores 00 06 early, reschedules
//   CallbackRoutePacket  only while Connected: statistics, handler->OnRoutePacket
//   CallbackCorruptPacket  statistics, handler->OnCorruptPacket(reason)
//   ProcessCookedPacket  dispatch (switch on byte 1 for types 0x00..0x1D when byte 0 == 0 and len > 1; everything else is an
//                                     application packet, including a lone 00):
//       00 00 zero escape     -> application packet starting at byte 1
//       00 01 Connect         -> negotiating: SendTerminatePacket(code, 12 same code / 11 other) (a no-op: PhysicalSend ignores status 0);
//                                connected & same code: Confirm re-sent with maxRaw = min(peer, ours); other code: InternalDisconnect(9)
//       00 02 Confirm         -> negotiating & code matches: adopt encryptCode, crcBytes, encryptMethod[2], maxRawPacketSize (5 dwords -> +0x11C,
//                                no clamp), SetupEncryptModel, status = Connected, handler->OnConnectComplete
//       00 03 Multi           -> {u8 len, cooked packet}*; overrun -> corrupt(1)
//       00 04 Big, 00 06 KeepAlive, 00 1C PortAlive, 00 1E RequestRemap, unknown types -> ignored
//       00 05 Terminate       -> reason @6 BE16 stored when len >= 8; matching connect code -> silent disconnect, InternalDisconnect(3)
//       00 07 ClockSync       -> (manager inducedLag <= 1000) 40-byte ClockReflect reply via PhysicalSend + peer statistics
//       00 08 ClockReflect    -> (inducedLag <= 1000) round trip / master sync bookkeeping
//       00 09..10             -> reliable channel (type-9)&3 created on demand; 00 11..14 Ack / 00 15..18 AckAll; 00 19 Group {varlen, cooked}*
//       00 1A / 00 1B Ordered -> 16-bit stamp, newer-than-last within 30000 delivered from byte 4 (separate last-stamp per type)
//       00 1D Unreachable     -> allowPortRemapping: RequestRemap (00 1E code encryptCode, unencrypted RawSend) for 5 s from the first, else disconnect(7)
//   PhysicalSend  UdpCodec::encode; only while Connected/DisconnectPending
//   BufferedSend  packets (<= 0xFF bytes, fit in min(maxRaw, Params.maxDataHoldSize)) are appended to the multi
//                                     buffer "00 03" {u8 len, packet}; a full/oversize situation flushes it first; the multi packet ALWAYS keeps the 00 03
//                                     wrapper (also with a single entry); returns the buffered address for ack dedupe
//   FlushMultiBuffer  sends the buffer when it holds more than the 2 header bytes and clears every channel's buffered-ack pointer
//   RawSend  manager ActualSend + statistics, lastSend/lastPortAlive stamps, reschedule
//   GiveTime  (negotiating: connect timeout / Connect resend; connected: clock sync (first right after the Confirm)
//                                     channels + reliableOverflowBytes, multi-buffer hold, keep-alive, port-alive, disconnect-pending flush, noDataTimeout)
//   SetupEncryptModel  UdpCodec::setupEncryptModel (XorBuffer key buffer from the PRNG)
//   PortUnreachable  ICMP port unreachable: after Params.icmpErrorRetryPeriod of continuous errors InternalDisconnect(IcmpError)
// Against a Core3 server the 2005 client resends ClockSync every ~10 s,
// because Core3's 00 08 replies carry no CRC (engine3 NetStatusResponse sets CRC checking off) and are CRC-rejected.
#ifndef SWG_NETWORK_UDPCONNECTION_H
#define SWG_NETWORK_UDPCONNECTION_H

#include "UdpCodec.h"
#include "UdpLibrary.h"
#include "UdpReliableChannel.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class UdpManager;

class UdpConnection : public IUdpReliableOwner
{
public:
    enum Status { cStatusNegotiating = 0, cStatusConnected = 1, cStatusDisconnected = 2, cStatusDisconnectPending = 3 };

    // client role: created by UdpManager::EstablishConnection. timeout < 0 uses Params.connectTimeout.
    UdpConnection(UdpManager *manager, uint32_t ip, uint16_t port, uint32_t connectCode, int timeout = -1);
    // server role (test only): created for an incoming 00 01 packet
    UdpConnection(UdpManager *manager, uint32_t ip, uint16_t port, const uint8_t *connectPacket, int connectPacketLen);
    ~UdpConnection();

    void SetHandler(UdpConnectionHandler *handler) { m_handler = handler; }
    UdpConnectionHandler *GetHandler() const { return m_handler; }
    // the pass-through slot of the original connection (+0x34): the sharedNetwork layer keeps its UdpConnectionMT here, which UdpManagerHandlerInternal hands to the
    // user supplied encrypt callbacks
    void SetPassThroughData(void *data) { m_passThroughData = data; }
    void *GetPassThroughData() const { return m_passThroughData; }

    // len == 0 or not connected: false
    bool Send(UdpChannel channel, const void *data, int dataLen);
    // public disconnect: flushes the multi buffer first (the original application calls InternalDisconnect(flushTimeout, Application))
    void Disconnect(int reason = cDisconnectReasonApplication, int flushTimeout = 0);
    void GiveTime();
    void FlushMultiBuffer();
    void SetSilentDisconnect(bool silent) { m_silentDisconnect = silent; }

    Status GetStatus() const { return m_status; }
    int GetDisconnectReason() const { return m_disconnectReason; }
    int GetOtherSideDisconnectReason() const { return m_otherSideDisconnectReason; }
    const UdpConnectionConfig &GetConfig() const { return m_config; }
    int GetEncryptExpansionBytes() const;
    const UdpManagerParams &GetManagerParams() const;
    UdpConnectionStatistics &Stats() { return m_stats; }
    uint32_t GetIp() const { return m_ip; }
    uint16_t GetPort() const { return m_port; }
    uint32_t GetConnectCode() const { return m_connectCode; }
    int64_t TotalPendingBytes() const;
    bool IsReliableIdle() const;
    int GetAveragePing() const;                       // average ack time of reliable channel 0
    int GetClockSyncSamples() const { return m_syncStatCount; }
    int GetMasterPingTime() const { return m_syncStatMasterRoundTime; }
    int GetLastPingTime() const { return m_syncStatLast; }
    int GetLowPingTime() const { return m_syncStatLow; }
    int GetHighPingTime() const { return m_syncStatHigh; }
    int GetAveragePingTime() const { return m_syncStatCount > 0 ? m_syncStatTotal / m_syncStatCount : 0; }
    // sync clock offset (server stamp - local stamp): case 8 (+0x198)
    uint32_t GetSyncTimeDelta() const { return m_syncTimeDelta; }
    uint32_t LocalSyncStampLong() const;              // Clock low 32 bits
    void GetChannelStatus(UdpChannel channel, UdpChannelStatus *status) const;
    // raw stamps read by UdpConnectionMT::LastSend / LastReceive and the no-data timeout written by
    // UdpConnectionMT::SetNoDataTimeout (*(udp+0xFC) := value)
    int64_t GetLastSendTime() const { return m_lastSendTime; }          // +0x140
    int64_t GetLastReceiveTime() const { return m_lastReceiveTime; }    // +0x148
    void SetNoDataTimeout(int noDataTimeout) { m_noDataTimeout = noDataTimeout; }   // +0xFC
    UdpReliableChannel *PeekReliable(int index) const { return m_reliable[index].get(); }

    // ---- called by UdpManager / UdpReliableChannel (public for the tests) ----
    void ProcessRawPacket(const uint8_t *data, int dataLen);
    void ProcessCookedPacket(const uint8_t *data, int dataLen) override;
    void PhysicalSend(const uint8_t *data, int dataLen);
    // returns the address of the buffered copy inside the multi buffer, or nullptr when it was sent directly
    uint8_t *BufferedSend(const uint8_t *data, int dataLen, const uint8_t *data2 = nullptr, int dataLen2 = 0) override;
    void RawSend(const uint8_t *data, int dataLen);
    void InternalDisconnect(int flushTimeout, int reason) override;
    void InternalDisconnect(int reason) { InternalDisconnect(0, reason); }
    void CallbackCorruptPacket(const uint8_t *data, int dataLen, int reason) override;
    void PortUnreachable();
    void FlagPortUnreachable() { m_flaggedPortUnreachable = true; }
    void ScheduleTimeNow() override;
    bool IsAttached() const { return m_attached; }     // false once InternalDisconnect unregistered it from the manager
    int64_t NextGiveTime() const { return m_nextGiveTime; }
    void ResetNextGiveTime(int64_t t) { m_nextGiveTime = t; }

    // replay/testing hook: enter the connected state with a known config (no handshake)
    void ForceConnected(const UdpConnectionConfig &config);
    // server role (test-only): adopt `config` and answer a Connect with the Confirm
    void AcceptIncoming(const UdpConnectionConfig &config);

    // IUdpReliableOwner
    int ConnectionMaxRawPacketSize() const override { return m_config.maxRawPacketSize; }
    int ConnectionCrcBytes() const override { return m_config.crcBytes; }
    int ConnectionEncryptExpansionBytes() const override { return m_encryptExpansionBytes; }
    int OldestUnacknowledgedTimeout() const override;
    void OnChannelStat(Stat stat) override;

private:
    friend class UdpManager;
    void InitCommon();
    void SetupEncryptModel();
    // the user supplied passes of the manager's handler bound to this connection; false when the manager has none
    bool BindUserSuppliedPasses(UserSuppliedPasses &passes);
    void InternalGiveTime();
    void CallbackRoutePacket(const uint8_t *data, int dataLen);
    bool InternalSend(int channel, const uint8_t *data, int dataLen, const uint8_t *data2, int dataLen2);
    void SendTerminatePacket(uint32_t connectCode, int reason);
    void SendConfirmPacket(int peerMaxRawPacketSize);
    void SendClockSync();
    UdpReliableChannel *GetReliable(int index);
    int ConnectionAge() const;

    UdpManager *m_manager;
    bool m_attached = true;                             // manager pointer valid (+0x38 != 0)
    UdpConnectionHandler *m_handler = nullptr;          // +0x1C4
    void *m_passThroughData = nullptr;                  // +0x34
    uint32_t m_ip;                                      // +0x20
    uint16_t m_port;                                    // +0x24
    uint32_t m_connectCode;                             // +0x3C
    Status m_status = cStatusNegotiating;               // +0x30
    int m_disconnectReason = cDisconnectReasonNone;     // +0x100
    int m_otherSideDisconnectReason = 0;                // +0x104
    bool m_silentDisconnect = false;                    // +0x109
    bool m_gettingTime = false;                         // +0x1C0
    bool m_flaggedPortUnreachable = false;              // +0x108
    UdpConnectionConfig m_config;                       // +0x11C.. (encryptCode, crcBytes, methods, maxRawPacketSize)
    int m_encryptExpansionBytes = 0;                    // +0x194
    int m_connectAttemptTimeout = 0;                    // +0xF8
    int m_keepAliveDelay = 0;                           // +0x1C8 (copy of Params.keepAliveDelay)
    int m_noDataTimeout = 0;                            // +0xFC (copy of Params.noDataTimeout)

    int64_t m_connectStartTime = 0;                     // +0xF0
    int64_t m_lastSendTime = 0;                         // +0x140
    int64_t m_lastReceiveTime = 0;                      // +0x148
    int64_t m_lastPortAliveTime = 0;                    // +0x150
    int64_t m_lastClockSyncTime = 0;                    // +0x130
    int64_t m_dataHoldTime = 0;                         // +0x138
    int64_t m_portRemapRequestStartStamp = 0;           // +0x1D8
    int64_t m_icmpErrorRetryStartStamp = 0;             // +0x1D0
    int64_t m_disconnectFlushStamp = 0;                 // +0x1E0
    int m_disconnectFlushTimeout = 0;                   // +0x1E8
    int64_t m_nextGiveTime = 0;                         // priority-queue key

    uint16_t m_orderedStampLast[2] = {0, 0};            // +0x168 / +0x16A
    uint32_t m_orderedCountOutgoing = 0;                // +0x164

    // multi buffer (+0x158 start / +0x15C end)
    std::vector<uint8_t> m_multiBuffer;
    size_t m_multiLen = 0;

    // clock sync bookkeeping (+0x198..+0x1BC)
    uint32_t m_syncTimeDelta = 0;
    int m_syncStatCount = 0, m_syncStatTotal = 0, m_syncStatLow = 0, m_syncStatHigh = 0, m_syncStatLast = 0;
    int m_syncStatMasterRoundTime = 0;
    int64_t m_syncStatMasterFixupTime = 0;

    std::unique_ptr<UdpReliableChannel> m_reliable[cUdpReliableChannelCount];
    UdpConnectionStatistics m_stats;
};

#endif
