// UdpLibrary.h -- shared enums, parameters and callback interfaces of the reconstructed SOE UdpLibrary.
//
#ifndef SWG_NETWORK_UDPLIBRARY_H
#define SWG_NETWORK_UDPLIBRARY_H

#include "UdpCodec.h"

#include <cstdint>
#include <string>

enum UdpChannel
{
    cUdpChannelUnreliable = 0,
    cUdpChannelUnreliableUnbuffered = 1,
    cUdpChannelOrdered = 2,
    cUdpChannelOrderedUnbuffered = 3,
    cUdpChannelReliable1 = 4,
    cUdpChannelReliable2 = 5,
    cUdpChannelReliable3 = 6,
    cUdpChannelReliable4 = 7,
    cUdpChannelCount = 8
};

enum UdpPacketType
{
    cUdpPacketZeroEscape = 0x00,
    cUdpPacketConnect = 0x01,
    cUdpPacketConfirm = 0x02,
    cUdpPacketMulti = 0x03,
    cUdpPacketBig = 0x04,
    cUdpPacketTerminate = 0x05,
    cUdpPacketKeepAlive = 0x06,
    cUdpPacketClockSync = 0x07,
    cUdpPacketClockReflect = 0x08,
    cUdpPacketReliable1 = 0x09,
    cUdpPacketFragment1 = 0x0D,
    cUdpPacketAck1 = 0x11,
    cUdpPacketAckAll1 = 0x15,
    cUdpPacketGroup = 0x19,
    cUdpPacketOrdered = 0x1A,
    cUdpPacketOrdered2 = 0x1B,
    cUdpPacketPortAlive = 0x1C,
    cUdpPacketUnreachableConnection = 0x1D,
    cUdpPacketRequestRemap = 0x1E
};

enum
{
    cUdpProtocolVersion = 2,      // VERIFIED: connect packet bytes 2..5 = 00 00 00 02
    cUdpPacketConnectSize = 14,   // VERIFIED: RawSend(…, 0x0E)
    cUdpPacketConfirmSize = 17,   // VERIFIED: 2+4+4+1+2+4 built
    cUdpPacketTerminateSize = 8,  // VERIFIED
    cUdpPacketClockSyncSize = 40, // VERIFIED: PhysicalSend(…, 0x28)
    cUdpPacketReliableSize = 4,   // VERIFIED: ReliablePacket rejects len <= 4
    cUdpReliableChannelCount = 4,
    cUdpHardMaxRawPacketSize = 0x4000, // VERIFIED clamp in UdpManager::UdpManager
    cUdpSequenceWindow = 0x7530        // VERIFIED 30000 window used for 16->64-bit sequence expansion
};

enum UdpDisconnectReason
{
    cDisconnectReasonNone = 0,
    cDisconnectReasonIcmpError,
    cDisconnectReasonTimeout,
    cDisconnectReasonOtherSideTerminated,
    cDisconnectReasonManagerDeleted,
    cDisconnectReasonConnectFail,
    cDisconnectReasonApplication,
    cDisconnectReasonUnreachableConnection,
    cDisconnectReasonUnacknowledgedTimeout,
    cDisconnectReasonNewConnectionAttempt,
    cDisconnectReasonConnectionRefused,
    cDisconnectReasonConnectError,
    cDisconnectReasonConnectingToSelf,
    cDisconnectReasonReliableOverflow,
    cDisconnectReasonCount
};

const char *UdpDisconnectReasonName(int reason);

// Per reliable channel configuration (UdpManager::Params::reliable[4], 0x2C bytes each at Params+0x88; the field order below
// is the order of the dwords copied by UdpReliableChannel's ctor and read by GiveTime).
// The defaults are the values the client's [SharedNetwork] config installs (ConfigSharedNetwork::install)
// UdpManager::Params::Params itself defaults resendDelayAdjust to 300 and fragmentSize to 0.
struct UdpReliableConfig
{
    int maxOutstandingBytes = 204800;    // +0x00 [SharedNetwork] maxOutstandingBytes default 0x32000
    int maxOutstandingPackets = 400;     // +0x04 maxOutstandingPackets default 0x190 (the channel clamps it to 30000)
    int maxInstandingPackets = 400;      // +0x08 maxInstandingPackets default 0x190
    int fragmentSize = 496;              // +0x0C fragmentSize default 0x1F0 (0 = connection max raw packet size)
    int trickleSize = 0;                 // +0x10 caps maxDataBytes when non-zero; max bytes per GiveTime when trickling
    int trickleRate = 0;                 // +0x14 ms between sends when non-zero
    int resendDelayAdjust = 500;         // +0x18 resendDelayAdjust default 0x1F4
    int resendDelayPercent = 125;        // +0x1C resendDelayPercent default 0x7D
    int resendDelayCap = 5000;           // +0x20 Params default 0x1388
    int congestionWindowMinimum = 0;     // +0x24 congestionWindowMinimum default 0
    bool outOfOrder = false;             // +0x28 deliver reliable packets out of order as they arrive
    bool processOnSend = false;          // +0x29 processOnSend default false
    bool coalesce = true;                // +0x2A Params+0xB2 = 1
    bool ackDeduping = true;             // +0x2B Params+0xB3 = 1
};

// UdpConnection::GetChannelStatus / UdpReliableChannel::GetChannelStatus: twelve ints.
struct UdpChannelStatus
{
    int totalPendingBytes = 0;             // logicalBytesQueued + reliableOutgoingBytes + coalesce bytes
    int queuedPackets = 0;                 // logical packets waiting
    int queuedBytes = 0;                   // bytes in the logical queue
    int incomingLargeTotal = 0;            // total bytes of the fragmented packet being reassembled
    int incomingLargeSoFar = 0;            // bytes received so far
    int oldestUnacknowledgedAge = 0;       // ms
    int duplicatePacketsReceived = 0;
    int resentPacketsAccelerated = 0;
    int resentPacketsTimedOut = 0;
    int congestionSlowStartThreshhold = 0;
    int congestionWindowSize = 0;
    int ackAveragePing = 0;
};

struct UdpManagerParams
{
    int port = 0;                         // 0 = ephemeral
    int portRange = 0;                    // Params+0x0C: 0 = bind `port` only, else try port..port+range-1 starting at a random one
    int maxConnections = 1;               // client: 1
    int maxRawPacketSize = 496;           // [SharedNetwork] maxRawPacketSize default 0x1F0
    int crcBytes = 2;                     // used only when ACCEPTING (server role); a client adopts the Confirm's
    EncryptMethod encryptMethod[2] = {cEncryptMethodNone, cEncryptMethodNone}; // server role only
    int keepAliveDelay = 15000;           // keepAliveDelay default 0x3A98 (Params::Params itself: 0)
    int portAliveDelay = 0;               // Params+0x20: send 00 1C on the socket every n ms (0 = off)
    int noDataTimeout = 46000;            // noDataTimeout default 0xB3B0
    int clockSyncDelay = 45000;           // client default 0xAFC8
    int outgoingBufferSize = 0x10000;     // Params+0x10: SO_SNDBUF
    int incomingBufferSize = 0x10000;     // Params+0x14: SO_RCVBUF
    int connectAttemptDelay = 1000;       // Params+0x64 default 0x3E8 (connect resend period)
    int connectTimeout = 30000;           // EstablishConnection timeout (conn+0xF8; the binary passes it per call, 0 = never). Client policy default.
    int maxDataHoldTime = 50;             // maxDataHoldTime default 0x32 (multi-buffer hold)
    int maxDataHoldSize = -1;             // Params+0x3C: -1 = maxRawPacketSize (manager ctor)
    int oldestUnacknowledgedTimeout = 90000; // default 0x15F90
    int reliableOverflowBytes = 2097152;  // default 0x200000
    int userSuppliedEncryptExpansionBytes = 1;  // Params+0x138 (client: 1, local_48)
    int userSuppliedEncryptExpansionBytes2 = 0; // Params+0x13C (client: unset = 0)
    bool replyUnreachableConnection = true;     // Params+0x24: answer unknown senders with 00 1D
    bool allowPortRemapping = true;       // Params+0x25: honour 00 1D / 00 1E remap requests
    bool allowAddressRemapping = false;   // Params+0x26
    int icmpErrorRetryPeriod = 5000;      // Params+0x28: tolerate ICMP unreachable this long before disconnecting
    bool processIcmpErrors = true;        // Params+0x60
    bool processIcmpErrorsDuringNegotiating = false; // Params+0x61
    UdpReliableConfig reliable[cUdpReliableChannelCount];

    // ---- reconstruction/test-only knobs (not in the 2005 Params) ----
    std::string bindIpAddress;             // Params+0x68 (char[32]): bind to this local address when it parses, else INADDR_ANY
    bool allowIncomingConnections = false; // server role for loopback tests
    bool bindLoopbackOnly = false;         // bind 127.0.0.1 instead of INADDR_ANY
    int simulateIncomingLossPercent = 0;   // Params+0x144 (real feature of the library)
    int simulateOutgoingLossPercent = 0;   // Params+0x140 (real feature of the library)
    uint32_t randomSeed = 0;               // 0 = from clock
    bool sendDisabled = false;             // drop every outgoing datagram (offline capture replay)
};

class UdpConnection;

// Callback interface (UdpConnectionHandler in the binary; RTTI .?AVUdpConnectionHandler@@).
class UdpConnectionHandler
{
public:
    virtual ~UdpConnectionHandler() {}
    virtual void OnRoutePacket(UdpConnection *con, const uint8_t *data, int dataLen) = 0;
    virtual void OnConnectComplete(UdpConnection *) {}
    virtual void OnTerminated(UdpConnection *) {}
    virtual void OnCrcReject(UdpConnection *, const uint8_t *, int) {}
    virtual void OnCorruptPacket(UdpConnection *, const uint8_t *, int, int /*reason*/) {}
};

// Statistics kept per connection (subset of the original's UdpConnectionStatistics block at conn+0x40..0xEF; the field names follow
struct UdpConnectionStatistics
{
    uint64_t totalPacketsSent = 0;        // +0x50
    uint64_t totalPacketsReceived = 0;    // +0x58
    uint64_t totalBytesSent = 0;          // +0x40
    uint64_t totalBytesReceived = 0;      // +0x48
    uint64_t crcRejectedPackets = 0;      // +0x60
    uint64_t orderRejectedPackets = 0;    // +0x68 (out-of-order ordered-channel packets dropped)
    uint64_t duplicatePacketsReceived = 0; // +0x70
    uint64_t resentPacketsTimedOut = 0;   // +0x78
    uint64_t resentPacketsAccelerated = 0; // +0x80
    uint64_t applicationPacketsSent = 0;  // +0x88
    uint64_t applicationPacketsReceived = 0; // +0x90
    uint64_t corruptPackets = 0;          // +0xA0
    uint64_t giveTimeIterations = 0;      // +0x98
    uint64_t multiPacketsSent = 0;        // reconstruction counters (not in the original block)
    uint64_t outOfOrderPacketsReceived = 0;
    uint64_t simulatedLossOut = 0;
    uint64_t simulatedLossIn = 0;
    uint64_t clockSyncSent = 0;
    uint64_t keepAlivesSent = 0;
    // diagnostic counters kept for the tests (derived by UdpConnection from what the channels hand over; not in the original)
    uint64_t groupPacketsSent = 0;
    uint64_t fragmentsSent = 0;
    uint64_t reliablePacketsSent = 0;
    uint64_t resentPackets = 0;
    uint64_t acksReceived = 0;
};

#endif
