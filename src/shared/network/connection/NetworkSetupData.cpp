// NetworkSetupData.cpp -- see NetworkSetupData.h.
#include "NetworkSetupData.h"

#include "ConfigSharedNetwork.h"

// The getter calls are made in the original's order (the order is not observable).
NetworkSetupData::NetworkSetupData()
    : crcBytes(ConfigSharedNetwork::getCrcBytes())
    , hashTableSize(ConfigSharedNetwork::getHashTableSize())
    , incomingBufferSize(ConfigSharedNetwork::getIncomingBufferSize())
    , outgoingBufferSize(ConfigSharedNetwork::getOutgoingBufferSize())
    , clockSyncDelay(ConfigSharedNetwork::getClockSyncDelay())
    , keepAliveDelay(ConfigSharedNetwork::getKeepAliveDelay())
    , maxConnections(ConfigSharedNetwork::getMaxConnections())
    , maxRawPacketSize(ConfigSharedNetwork::getMaxRawPacketSize())
    , maxInstandingPackets(ConfigSharedNetwork::getMaxInstandingPackets())
    , maxOutstandingBytes(ConfigSharedNetwork::getMaxOutstandingBytes())
    , maxOutstandingPackets(ConfigSharedNetwork::getMaxOutstandingPackets())
    , processIcmpErrors(ConfigSharedNetwork::getProcessIcmpErrors())
    , processOnSend(ConfigSharedNetwork::getProcessOnSend())
    , fragmentSize(ConfigSharedNetwork::getFragmentSize())
    , pooledPacketMax(ConfigSharedNetwork::getPooledPacketMax())
    , pooledPacketSize(ConfigSharedNetwork::getPooledPacketSize())
    , pooledPacketInitial(ConfigSharedNetwork::getPooledPacketInitial())
    , packetHistoryMax(ConfigSharedNetwork::getPacketHistoryMax())
    , logAllNetworkTraffic(ConfigSharedNetwork::getLogAllNetworkTraffic())
    , oldestUnacknowledgedTimeout(ConfigSharedNetwork::getOldestUnacknowledgedTimeout())
    , overflowLimit(ConfigSharedNetwork::getOverflowLimit())
    , congestionWindowMinimum(ConfigSharedNetwork::getCongestionWindowMinimum())
    , maxDataHoldTime(ConfigSharedNetwork::getMaxDataHoldTime())
    , resendDelayAdjust(ConfigSharedNetwork::getResendDelayAdjust())
    , resendDelayPercent(ConfigSharedNetwork::getResendDelayPercent())
    , noDataTimeout(ConfigSharedNetwork::getNoDataTimeout())
    , reliableOverflowBytes(ConfigSharedNetwork::getReliableOverflowBytes())
    , icmpErrorRetryPeriod(ConfigSharedNetwork::getIcmpErrorRetryPeriod())
    , maxDataHoldSize(ConfigSharedNetwork::getMaxDataHoldSize())
    , port(0)
    , bindInterface("")
    , compress(false)
    , allowPortRemapping(ConfigSharedNetwork::getAllowPortRemapping())
    , useTcp(ConfigSharedNetwork::getUseTcp())
{
}

NetworkSetupData::~NetworkSetupData()
{
}
