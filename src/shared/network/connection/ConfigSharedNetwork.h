// ConfigSharedNetwork.h -- the [SharedNetwork] settings of the client configuration.
//
//
// The table is the single description of the settings: it declares the getters here and defines the storage, the loading and the
// getters in ConfigSharedNetwork.cpp.  Unlike the original (one global ConfigFile) install() takes the ConfigFile to read.
#ifndef SWG_NETWORK_CONNECTION_CONFIGSHAREDNETWORK_H
#define SWG_NETWORK_CONNECTION_CONFIGSHAREDNETWORK_H

class ConfigFile;

// SETTING(type, Getter, "key", default, getter address);  OWN_GETTER for the one setting whose getter has its own body;
// RESERVED_PORTS marks where the installer reads the reservedPort[] list.
#define SWG_SHARED_NETWORK_SETTINGS(SETTING, OWN_GETTER, RESERVED_PORTS) \
    SETTING(bool, LogAllNetworkTraffic, "logAllNetworkTraffic", false, 0x012BB800) \
    SETTING(int, CrcBytes, "crcBytes", 2, 0x012BB6F0) \
    SETTING(int, HashTableSize, "hashTableSize", 100, 0x012BB700) \
    SETTING(int, IncomingBufferSize, "incomingBufferSize", 0x400000, 0x012BB710) \
    SETTING(int, OutgoingBufferSize, "outgoingBufferSize", 0x400000, 0x012BB720) \
    SETTING(int, MaxConnections, "maxConnections", 1000, 0x012BB740) \
    SETTING(int, MaxRawPacketSize, "maxRawPacketSize", 0x1f0, 0x012BB750) \
    SETTING(int, MaxInstandingPackets, "maxInstandingPackets", 400, 0x012BB760) \
    SETTING(int, MaxOutstandingBytes, "maxOutstandingBytes", 0x32000, 0x012BB770) \
    SETTING(int, MaxOutstandingPackets, "maxOutstandingPackets", 400, 0x012BB780) \
    SETTING(bool, ProcessOnSend, "processOnSend", false, 0x012BB790) \
    SETTING(bool, ProcessIcmpErrors, "processIcmpErrors", true, 0x012BB7A0) \
    SETTING(int, FragmentSize, "fragmentSize", 0x1f0, 0x012BB7B0) \
    SETTING(int, PooledPacketMax, "pooledPacketMax", 0x400, 0x012BB7D0) \
    SETTING(int, PooledPacketSize, "pooledPacketSize", -1, 0x012BB7E0) \
    SETTING(int, PacketHistoryMax, "packetHistoryMax", 100, 0x012BB7F0) \
    SETTING(int, OldestUnacknowledgedTimeout, "oldestUnacknowledgedTimeout", 90000, 0x012BB810) \
    SETTING(int, OverflowLimit, "overflowLimit", 0, 0x012BB7C0) \
    SETTING(int, ReportStatisticsInterval, "reportStatisticsInterval", 60000, 0x012BB820) \
    SETTING(int, PacketSizeWarnThreshold, "packetSizeWarnThreshold", 0, 0x012BB830) \
    SETTING(int, PacketCountWarnThreshold, "packetCountWarnThreshold", 0, 0x012BB840) \
    SETTING(int, ByteCountWarnThreshold, "byteCountWarnThreshold", 0, 0x012BB860) \
    SETTING(bool, ReportMessages, "reportMessages", false, 0x012BB850) \
    SETTING(int, CongestionWindowMinimum, "congestionWindowMinimum", 0, 0x012BB6C0) \
    SETTING(int, StallReportDelay, "stallReportDelay", 30000, 0x012BB6B0) \
    SETTING(bool, EnableFlushAndConfirmAllData, "enableFlushAndConfirmAllData", true, 0x012BB6D0) \
    SETTING(bool, FatalOnConnectionClosed, "fatalOnConnectionClosed", false, 0x012BB690) \
    SETTING(int, LogBackloggedPacketThreshold, "logBackloggedPacketThreshold", 65000, 0x012BB650) \
    OWN_GETTER(bool, UseNetworkThread, "useNetworkThread", false, 0x012BB870) \
    SETTING(int, NetworkThreadSleepTimeMs, "networkThreadSleepTimeMs", 20, 0x012BB8A0) \
    SETTING(int, KeepAliveDelay, "keepAliveDelay", 15000, 0x012BB6A0) \
    SETTING(int, PooledPacketInitial, "pooledPacketInitial", 0x400, 0x012BB6E0) \
    SETTING(int, MaxDataHoldTime, "maxDataHoldTime", 50, 0x012BB680) \
    SETTING(int, ResendDelayAdjust, "resendDelayAdjust", 500, 0x012BB660) \
    SETTING(int, ResendDelayPercent, "resendDelayPercent", 125, 0x012BB670) \
    SETTING(int, NetworkThreadPriority, "networkThreadPriority", 3, 0x012BB8B0) \
    SETTING(int, NoDataTimeout, "noDataTimeout", 46000, 0x012BB8C0) \
    SETTING(int, ReliableOverflowBytes, "reliableOverflowBytes", 0x200000, 0x012BB8D0) \
    SETTING(int, IcmpErrorRetryPeriod, "icmpErrorRetryPeriod", 2000, 0x012BB8E0) \
    SETTING(int, MaxDataHoldSize, "maxDataHoldSize", -1, 0x012BB8F0) \
    SETTING(bool, AllowPortRemapping, "allowPortRemapping", true, 0x012BB900) \
    SETTING(bool, UseTcp, "useTcp", true, 0x012BB910) \
    SETTING(int, TcpMinimumFrame, "tcpMinimumFrame", 1000, 0x012BB920) \
    SETTING(bool, ReportUdpDisconnects, "reportUdpDisconnects", false, 0x012BB930) \
    SETTING(bool, ReportTcpDisconnects, "reportTcpDisconnects", true, 0x012BB940) \
    SETTING(bool, LogConnectionConstructionDestruction, "logConnectionConstructionDestruction", false, 0x012BB950) \
    SETTING(bool, LogConnectionOpenedClosed, "logConnectionOpenedClosed", false, 0x012BB960) \
    SETTING(bool, LogConnectionDeferredMessagesWarning, "logConnectionDeferredMessagesWarning", false, 0x012BB970) \
    SETTING(int, LogConnectionDeferredMessagesWarningInterval, "logConnectionDeferredMessagesWarningInterval", 1000, 0x012BB980) \
    SETTING(int, MaxTCPRetries, "maxTCPRetries", 1, 0x012BB990) \
    SETTING(bool, LogSendingTooMuchData, "logSendingTooMuchData", true, 0x012BBA20) \
    RESERVED_PORTS \
    SETTING(bool, NetworkHandlerDispatchThrottle, "networkHandlerDispatchThrottle", false, 0x012BB9F0) \
    SETTING(int, NetworkHandlerDispatchThrottleTimeMilliseconds, "networkHandlerDispatchThrottleTimeMilliseconds", 100, 0x012BBA00) \
    SETTING(int, NetworkHandlerDispatchQueueSize, "networkHandlerDispatchQueueSize", 0x400, 0x012BBA10)

class ConfigSharedNetwork
{
public:
    static void install(const ConfigFile &config, int clockSyncDelay);
    static void installDefaults(int clockSyncDelay);                      // install() with an empty ConfigFile
    static void remove();
    static bool isInstalled();

    static int getClockSyncDelay();                       // the installer's argument
    static bool getIsPortReserved(unsigned short port);

#define SWG_CSN_GETTER_DECLARATION(type, Getter, key, fallback, address) static type get##Getter();
    SWG_SHARED_NETWORK_SETTINGS(SWG_CSN_GETTER_DECLARATION, SWG_CSN_GETTER_DECLARATION, )
#undef SWG_CSN_GETTER_DECLARATION
};

#endif
