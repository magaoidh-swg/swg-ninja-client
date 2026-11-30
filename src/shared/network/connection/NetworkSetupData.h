// NetworkSetupData.h -- the parameter block a Connection / Service is created from.
//
#ifndef SWG_NETWORK_CONNECTION_NETWORKSETUPDATA_H
#define SWG_NETWORK_CONNECTION_NETWORKSETUPDATA_H

#include <cstddef>
#include <string>
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class NetworkSetupData
{
public:
    NetworkSetupData();
    virtual ~NetworkSetupData();

public:
    int             crcBytes;
    int             hashTableSize;
    int             incomingBufferSize;
    int             outgoingBufferSize;
    int             clockSyncDelay;
    int             keepAliveDelay;
    int             maxConnections;
    int             maxRawPacketSize;
    int             maxInstandingPackets;
    int             maxOutstandingBytes;
    int             maxOutstandingPackets;
    bool            processIcmpErrors;
    bool            processOnSend;
    int             fragmentSize;
    int             pooledPacketMax;
    int             pooledPacketSize;
    int             pooledPacketInitial;
    int             packetHistoryMax;
    bool            logAllNetworkTraffic;
    int             oldestUnacknowledgedTimeout;
    int             overflowLimit;
    int             congestionWindowMinimum;
    int             maxDataHoldTime;
    int             resendDelayAdjust;
    int             resendDelayPercent;
    int             noDataTimeout;
    int             reliableOverflowBytes;
    int             icmpErrorRetryPeriod;
    int             maxDataHoldSize;
    unsigned short  port;
    std::string     bindInterface;
    bool            compress;
    bool            allowPortRemapping;
    bool            useTcp;
};

SWG_ORIGINAL_LAYOUT(offsetof(NetworkSetupData, crcBytes) == 0x04, "NetworkSetupData layout (original +0x04)");
SWG_ORIGINAL_LAYOUT(offsetof(NetworkSetupData, clockSyncDelay) == 0x14, "NetworkSetupData layout (original +0x14)");
SWG_ORIGINAL_LAYOUT(offsetof(NetworkSetupData, processIcmpErrors) == 0x30, "NetworkSetupData layout (original +0x30)");
SWG_ORIGINAL_LAYOUT(offsetof(NetworkSetupData, fragmentSize) == 0x34, "NetworkSetupData layout (original +0x34)");
SWG_ORIGINAL_LAYOUT(offsetof(NetworkSetupData, logAllNetworkTraffic) == 0x48, "NetworkSetupData layout (original +0x48)");
SWG_ORIGINAL_LAYOUT(offsetof(NetworkSetupData, resendDelayPercent) == 0x60, "NetworkSetupData layout (original +0x60)");
SWG_ORIGINAL_LAYOUT(offsetof(NetworkSetupData, maxDataHoldSize) == 0x70, "NetworkSetupData layout (original +0x70)");
SWG_ORIGINAL_LAYOUT(offsetof(NetworkSetupData, port) == 0x74, "NetworkSetupData layout (original +0x74)");
SWG_ORIGINAL_LAYOUT(offsetof(NetworkSetupData, bindInterface) == 0x78, "NetworkSetupData layout (original +0x78)");

#endif
