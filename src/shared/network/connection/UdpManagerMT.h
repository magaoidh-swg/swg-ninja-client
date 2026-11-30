// UdpManagerMT.h -- the thread-safe, reference-counted facade the sharedNetwork layer uses instead of UdpManager.
//
#ifndef SWG_NETWORK_CONNECTION_UDPMANAGERMT_H
#define SWG_NETWORK_CONNECTION_UDPMANAGERMT_H

#include "UdpHandlerMT.h"
#include "UdpLibrary.h"

#include <cstdint>

class LogicalPacket;
class UdpConnectionMT;
class UdpManager;

class UdpManagerMT
{
public:
    struct ReliableParams
    {
        ReliableParams();
        int maxOutstandingBytes;        // [0x22] 0x32000 (200 * 1024)
        int maxOutstandingPackets;      // [0x23] 400
        int maxInstandingPackets;       // [0x24] 400
        int fragmentSize;               // [0x25] 0 (= maxRawPacketSize)
        int resendDelayAdjust;          // [0x28] 300
        int resendDelayPercent;         // [0x29] 125
        int congestionWindowMinimum;    // [0x2B] 0
        bool processOnSend;             // +0xB1 false
    };

    struct Params
    {
        Params();
        UdpManagerHandlerInternal *handler;     // [0]    0
        int maxConnections;                     // [1]    10
        int port;                               // [2]    0
        int outgoingBufferSize;                 // [4]    0x10000
        int incomingBufferSize;                 // [5]    0x10000
        int packetHistoryMax;                   // [6]    100
        int keepAliveDelay;                     // [7]    0
        bool allowPortRemapping;                // +0x25  true
        int icmpErrorRetryPeriod;               // [10]   5000
        int noDataTimeout;                      // [0xB]  0
        int oldestUnacknowledgedTimeout;        // [0xC]  90000
        int reliableOverflowBytes;              // [0xD]  0
        int maxDataHoldTime;                    // [0xE]  0x32
        int maxDataHoldSize;                    // [0xF]  -1
        int maxRawPacketSize;                   // [0x10] 0x200
        int hashTableSize;                      // [0x11] 100
        int clockSyncDelay;                     // [0x13] 0
        int pooledPacketMax;                    // [0x14] 1000
        int pooledPacketInitial;                // [0x15] 0
        int pooledPacketSize;                   // [0x16] -1
        bool processIcmpErrors;                 // [0x18] true
        int connectAttemptDelay;                // [0x19] 1000
        char bindIpAddress[32];                 // [0x1A..0x21] ""
        ReliableParams reliable[4];             // [0x22..]
        int crcBytes;                           // 0 (the field sits in the zero-filled block after reliable[])
        EncryptMethod encryptMethod[2];         // none, none (same block)
        int userSuppliedEncryptExpansionBytes;  // 0 (same block)
        // adapter-only: the repository's UdpManager accepts incoming connections only when asked to (Service sets this)
        bool allowIncomingConnections;
    };

    explicit UdpManagerMT(Params *params);

    void AddRef();
    void Release();

    void GiveTime();

    UdpConnectionMT *EstablishConnection(char const *serverAddress, int serverPort, int timeout = 0);
    LogicalPacket const *CreatePacket(void const *data, int dataLen, void const *data2 = 0, int dataLen2 = 0);
    void ClearHandler();
    int GetLocalPort();

    UdpManager *getUdpManager() const { return m_udpManager; }

private:
    UdpManagerMT(UdpManagerMT const &);
    UdpManagerMT &operator=(UdpManagerMT const &);
    ~UdpManagerMT();

private:
    int m_refCount;
    UdpManager *m_udpManager;
    UdpManagerHandlerInternal *m_handler;
};

#endif
