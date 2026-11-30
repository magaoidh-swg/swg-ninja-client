// netconn_unit_test.cpp -- behaviour tests of the sharedNetwork connection layer.  The real-socket scenarios are in
// netconn_loopback_test.cpp.
#include "NetconnTest.h"
#include "PerThreadData.h"

#include "Address.h"
#include "ByteStream.h"
#include "ConfigFile.h"
#include "ConfigSharedNetwork.h"
#include "Connection.h"
#include "DeferredSend.h"
#include "Events.h"
#include "ExitChain.h"
#include "LogicalPacket.h"
#include "ManagerHandler.h"
#include "NetworkHandler.h"
#include "NetworkSetupData.h"
#include "Service.h"
#include "SetupSharedNetwork.h"
#include "Sock.h"
#include "TcpClient.h"
#include "UdpLibraryMT.h"
#include "UdpSock.h"
#include "ZlibCompressor.h"

#include <winsock2.h>

#include <functional>
#include <map>
#include <memory>

using namespace NetconnTest;

namespace
{
    // ---------------------------------------------------------------------------------------------------------------------------
    // a Connection that records what it is told
    // ---------------------------------------------------------------------------------------------------------------------------
    class TestConnection : public Connection
    {
    public:
        TestConnection(const std::string &a, unsigned short p, const NetworkSetupData &s) : Connection(a, p, s), opened(0), closed(0) {}
        TestConnection(UdpConnectionMT *u, TcpClient *t) : Connection(u, t), opened(0), closed(0) {}
        virtual ~TestConnection() {}

        virtual void onConnectionClosed() { ++closed; }
        virtual void onConnectionOpened() { ++opened; }
        virtual void onReceive(const Archive::ByteStream &bs) { received.push_back(std::vector<uint8_t>(bs.getBuffer(), bs.getBuffer() + bs.getSize())); }
        using Connection::onConnectionClosed;
        using Connection::onConnectionOpened;

        void recvRaw(const unsigned char *b, int n) { Connection::receive(b, n); }
        void setSvc(Service *s) { setService(s); }
        UdpConnectionMT *udp() { return udpConnection; }

        std::vector<std::vector<uint8_t> > received;
        int opened;
        int closed;
    };

    // exposes NetworkHandler's protected statics
    struct Probe : public NetworkHandler
    {
        static void feed(Connection *c, const unsigned char *d, int n) { NetworkHandler::onReceive(c, d, n); }
        static uint64_t frame() { return NetworkHandler::getCurrentFrame(); }
        static void disconnect(Connection *c) { NetworkHandler::disconnectConnection(c); }
    };

    Archive::ByteStream bytes(const char *s)
    {
        return Archive::ByteStream(reinterpret_cast<const uint8_t *>(s), std::strlen(s));
    }

    void freshState()
    {
        NetworkHandler::resetForTesting();
        clearCapture();
        FoundationDebug::setStrict(false);
    }

    std::string cfg(const std::string &body)
    {
        return "[SharedNetwork]\n" + body;
    }
    void installConfig(const std::string &body, int clockSyncDelay = 45000)
    {
        ConfigFile c;
        c.loadString(cfg(body), ".", "<test>");
        ConfigSharedNetwork::install(c, clockSyncDelay);
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    // ConfigSharedNetwork and its getters
    // ---------------------------------------------------------------------------------------------------------------------------
    struct ConfigRow
    {
        const char *key;
        long (*get)();
        long defaultValue;
        bool isBool;
    };
#define ROW_I(key, getter, def) { key, []() -> long { return ConfigSharedNetwork::getter(); }, def, false }
#define ROW_B(key, getter, def) { key, []() -> long { return ConfigSharedNetwork::getter() ? 1 : 0; }, def, true }
    // key, getter, default exactly as (decimal value of the hex literal)
    const ConfigRow kRows[] = {
        ROW_B("logAllNetworkTraffic", getLogAllNetworkTraffic, 0),
        ROW_I("crcBytes", getCrcBytes, 2),
        ROW_I("hashTableSize", getHashTableSize, 100),
        ROW_I("incomingBufferSize", getIncomingBufferSize, 0x400000),
        ROW_I("outgoingBufferSize", getOutgoingBufferSize, 0x400000),
        ROW_I("maxConnections", getMaxConnections, 1000),
        ROW_I("maxRawPacketSize", getMaxRawPacketSize, 0x1f0),
        ROW_I("maxInstandingPackets", getMaxInstandingPackets, 400),
        ROW_I("maxOutstandingBytes", getMaxOutstandingBytes, 0x32000),
        ROW_I("maxOutstandingPackets", getMaxOutstandingPackets, 400),
        ROW_B("processOnSend", getProcessOnSend, 0),
        ROW_B("processIcmpErrors", getProcessIcmpErrors, 1),
        ROW_I("fragmentSize", getFragmentSize, 0x1f0),
        ROW_I("pooledPacketMax", getPooledPacketMax, 0x400),
        ROW_I("pooledPacketSize", getPooledPacketSize, -1),
        ROW_I("packetHistoryMax", getPacketHistoryMax, 100),
        ROW_I("oldestUnacknowledgedTimeout", getOldestUnacknowledgedTimeout, 90000),
        ROW_I("overflowLimit", getOverflowLimit, 0),
        ROW_I("reportStatisticsInterval", getReportStatisticsInterval, 60000),
        ROW_I("packetSizeWarnThreshold", getPacketSizeWarnThreshold, 0),
        ROW_I("packetCountWarnThreshold", getPacketCountWarnThreshold, 0),
        ROW_I("byteCountWarnThreshold", getByteCountWarnThreshold, 0),
        ROW_B("reportMessages", getReportMessages, 0),
        ROW_I("congestionWindowMinimum", getCongestionWindowMinimum, 0),
        ROW_I("stallReportDelay", getStallReportDelay, 30000),
        ROW_B("enableFlushAndConfirmAllData", getEnableFlushAndConfirmAllData, 1),
        ROW_B("fatalOnConnectionClosed", getFatalOnConnectionClosed, 0),
        ROW_I("logBackloggedPacketThreshold", getLogBackloggedPacketThreshold, 65000),
        ROW_I("networkThreadSleepTimeMs", getNetworkThreadSleepTimeMs, 0x14),
        ROW_I("keepAliveDelay", getKeepAliveDelay, 15000),
        ROW_I("pooledPacketInitial", getPooledPacketInitial, 0x400),
        ROW_I("maxDataHoldTime", getMaxDataHoldTime, 0x32),
        ROW_I("resendDelayAdjust", getResendDelayAdjust, 500),
        ROW_I("resendDelayPercent", getResendDelayPercent, 0x7d),
        ROW_I("networkThreadPriority", getNetworkThreadPriority, 3),
        ROW_I("noDataTimeout", getNoDataTimeout, 46000),
        ROW_I("reliableOverflowBytes", getReliableOverflowBytes, 0x200000),
        ROW_I("icmpErrorRetryPeriod", getIcmpErrorRetryPeriod, 2000),
        ROW_I("maxDataHoldSize", getMaxDataHoldSize, -1),
        ROW_B("allowPortRemapping", getAllowPortRemapping, 1),
        ROW_I("tcpMinimumFrame", getTcpMinimumFrame, 1000),
        ROW_B("reportUdpDisconnects", getReportUdpDisconnects, 0),
        ROW_B("reportTcpDisconnects", getReportTcpDisconnects, 1),
        ROW_B("logConnectionConstructionDestruction", getLogConnectionConstructionDestruction, 0),
        ROW_B("logConnectionOpenedClosed", getLogConnectionOpenedClosed, 0),
        ROW_B("logConnectionDeferredMessagesWarning", getLogConnectionDeferredMessagesWarning, 0),
        ROW_I("logConnectionDeferredMessagesWarningInterval", getLogConnectionDeferredMessagesWarningInterval, 1000),
        ROW_I("maxTCPRetries", getMaxTCPRetries, 1),
        ROW_B("logSendingTooMuchData", getLogSendingTooMuchData, 1),
        ROW_B("networkHandlerDispatchThrottle", getNetworkHandlerDispatchThrottle, 0),
        ROW_I("networkHandlerDispatchThrottleTimeMilliseconds", getNetworkHandlerDispatchThrottleTimeMilliseconds, 100),
        ROW_I("networkHandlerDispatchQueueSize", getNetworkHandlerDispatchQueueSize, 0x400),
    };
    const int kRowCount = static_cast<int>(sizeof(kRows) / sizeof(kRows[0]));

    void testConfig()
    {
        freshState();
        // defaults
        ConfigSharedNetwork::installDefaults(45000);
        CHECK(ConfigSharedNetwork::isInstalled());
        for (int i = 0; i < kRowCount; ++i)
        {
            if (kRows[i].get() != kRows[i].defaultValue)
                std::printf("  default mismatch: %s got %ld want %ld\n", kRows[i].key, kRows[i].get(), kRows[i].defaultValue);
            CHECK_EQ(kRows[i].get(), kRows[i].defaultValue);
        }
        CHECK_EQ(ConfigSharedNetwork::getClockSyncDelay(), 45000);
        CHECK(ConfigSharedNetwork::getUseTcp());                       // default true (push 1)
        CHECK(!ConfigSharedNetwork::getUseNetworkThread());
        CHECK(!ConfigSharedNetwork::getIsPortReserved(1234));

        // every key can be overridden independently (booleans: any non-zero number reads as true)
        std::string body;
        for (int i = 0; i < kRowCount; ++i)
        {
            char line[160];
            _snprintf(line, sizeof(line), "%s=%ld\n", kRows[i].key, kRows[i].defaultValue + 7 + i);
            body += line;
        }
        installConfig(body, 123);
        for (int i = 0; i < kRowCount; ++i)
        {
            const long want = kRows[i].isBool ? 1 : kRows[i].defaultValue + 7 + i;
            if (kRows[i].get() != want)
                std::printf("  override mismatch: %s got %ld want %ld\n", kRows[i].key, kRows[i].get(), want);
            CHECK_EQ(kRows[i].get(), want);
        }
        CHECK_EQ(ConfigSharedNetwork::getClockSyncDelay(), 123);

        // reservedPort[0..] is read until the first 0 (loop inside)
        installConfig("reservedPort=5000\nreservedPort=5001\nreservedPort=61000\n");
        CHECK(ConfigSharedNetwork::getIsPortReserved(5000));
        CHECK(ConfigSharedNetwork::getIsPortReserved(5001));
        CHECK(ConfigSharedNetwork::getIsPortReserved(61000));
        CHECK(!ConfigSharedNetwork::getIsPortReserved(5002));
        CHECK(!ConfigSharedNetwork::getIsPortReserved(0));
        installConfig("");                                                      // a reinstall replaces the set
        CHECK(!ConfigSharedNetwork::getIsPortReserved(5000));

        // useNetworkThread with useTcp is refused with a warning and the flag stays cleared
        installConfig("useNetworkThread=1\n");
        clearCapture();
        CHECK(!ConfigSharedNetwork::getUseNetworkThread());
        CHECK(anyReportContains("useNetworkThread is unsupported when useTcp is enabled.  useNetworkThread has been disabled."));
        installConfig("useNetworkThread=1\nuseTcp=0\n");
        CHECK(ConfigSharedNetwork::getUseNetworkThread());
        CHECK(!ConfigSharedNetwork::getUseTcp());

        // SetupSharedNetwork
        SetupSharedNetwork::SetupData d;
        SetupSharedNetwork::getDefaultClientSetupData(d);
        CHECK_EQ(d.m_clockSyncDelay, 45000);
        SetupSharedNetwork::getDefaultServerSetupData(d);
        CHECK_EQ(d.m_clockSyncDelay, 0);
        ConfigFile empty;
        SetupSharedNetwork::install(empty, d);
        CHECK(SetupSharedNetwork::isInstalled());
        CHECK_EQ(ConfigSharedNetwork::getClockSyncDelay(), 0);
        SetupSharedNetwork::remove();
        CHECK(!SetupSharedNetwork::isInstalled());

        // remove clears the installed flag
        ConfigSharedNetwork::remove();
        CHECK(!ConfigSharedNetwork::isInstalled());
        ConfigSharedNetwork::installDefaults(45000);
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    // NetworkSetupData
    // ---------------------------------------------------------------------------------------------------------------------------
    void testSetupData()
    {
        freshState();
        installConfig("crcBytes=3\nhashTableSize=11\nincomingBufferSize=12\noutgoingBufferSize=13\nkeepAliveDelay=14\nmaxConnections=15\nmaxRawPacketSize=700\n"
                      "maxInstandingPackets=17\nmaxOutstandingBytes=18\nmaxOutstandingPackets=19\nprocessIcmpErrors=0\nprocessOnSend=1\nfragmentSize=22\n"
                      "pooledPacketMax=23\npooledPacketSize=24\npooledPacketInitial=25\npacketHistoryMax=26\nlogAllNetworkTraffic=1\n"
                      "oldestUnacknowledgedTimeout=28\noverflowLimit=29\ncongestionWindowMinimum=30\nmaxDataHoldTime=31\nresendDelayAdjust=32\n"
                      "resendDelayPercent=33\nnoDataTimeout=34\nreliableOverflowBytes=35\nicmpErrorRetryPeriod=36\nmaxDataHoldSize=37\nallowPortRemapping=0\nuseTcp=0\n",
                      777);
        NetworkSetupData s;
        CHECK_EQ(s.crcBytes, 3);
        CHECK_EQ(s.hashTableSize, 11);
        CHECK_EQ(s.incomingBufferSize, 12);
        CHECK_EQ(s.outgoingBufferSize, 13);
        CHECK_EQ(s.clockSyncDelay, 777);
        CHECK_EQ(s.keepAliveDelay, 14);
        CHECK_EQ(s.maxConnections, 15);
        CHECK_EQ(s.maxRawPacketSize, 700);
        CHECK_EQ(s.maxInstandingPackets, 17);
        CHECK_EQ(s.maxOutstandingBytes, 18);
        CHECK_EQ(s.maxOutstandingPackets, 19);
        CHECK(!s.processIcmpErrors);
        CHECK(s.processOnSend);
        CHECK_EQ(s.fragmentSize, 22);
        CHECK_EQ(s.pooledPacketMax, 23);
        CHECK_EQ(s.pooledPacketSize, 24);
        CHECK_EQ(s.pooledPacketInitial, 25);
        CHECK_EQ(s.packetHistoryMax, 26);
        CHECK(s.logAllNetworkTraffic);
        CHECK_EQ(s.oldestUnacknowledgedTimeout, 28);
        CHECK_EQ(s.overflowLimit, 29);
        CHECK_EQ(s.congestionWindowMinimum, 30);
        CHECK_EQ(s.maxDataHoldTime, 31);
        CHECK_EQ(s.resendDelayAdjust, 32);
        CHECK_EQ(s.resendDelayPercent, 33);
        CHECK_EQ(s.noDataTimeout, 34);
        CHECK_EQ(s.reliableOverflowBytes, 35);
        CHECK_EQ(s.icmpErrorRetryPeriod, 36);
        CHECK_EQ(s.maxDataHoldSize, 37);
        CHECK_EQ(s.port, 0);
        CHECK(s.bindInterface.empty());
        CHECK(!s.compress);
        CHECK(!s.allowPortRemapping);
        CHECK(!s.useTcp);
        ConfigSharedNetwork::installDefaults(45000);
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    // ---------------------------------------------------------------------------------------------------------------------------
    void testAddress()
    {
        Address any;
        CHECK_STR(any.getHostAddress(), "0.0.0.0");
        CHECK_EQ(any.getHostPort(), 0);
        CHECK_EQ(any.getSockAddr4().sin_family, AF_INET);
        CHECK_EQ(any.hashFunction(), static_cast<size_t>(0));

        Address a("192.168.10.200", 44453);
        CHECK_STR(a.getHostAddress(), "192.168.10.200");
        CHECK_EQ(a.getHostPort(), 44453);
        CHECK_EQ(a.getSockAddr4().sin_port, htons(44453));
        CHECK_EQ(a.getSockAddr4().sin_addr.s_addr, inet_addr("192.168.10.200"));
        CHECK_EQ(a.hashFunction(), static_cast<size_t>(inet_addr("192.168.10.200")));

        Address empty("", 7);                                  // empty string -> INADDR_ANY, then convertFromSockAddr
        CHECK_STR(empty.getHostAddress(), "0.0.0.0");
        CHECK_EQ(empty.getHostPort(), 7);

        // a numeric string is normalised through inet_addr (leading zeros are octal-free here, so use a clean one)
        Address b("10.0.0.1", 1);
        CHECK(!(a == b) && a != b);
        Address c(a);
        CHECK(c == a && !(c != a));
        Address d("192.168.10.200", 44454);
        CHECK(!(a == d));
        CHECK(a < d && d > a && !(d < a) && !(a > d));          // equal address, port as stored (network order) compared
        CHECK(!(a < a) && !(a > a));

        // ordering is by the RAW (network order) s_addr then the RAW port
        Address lo("1.0.0.2", 80), hi("2.0.0.1", 80);           // s_addr is read as a little endian dword (1.0.0.2 is 02 00 00 01): the expected order is computed from the data
        const bool expectLess = lo.getSockAddr4().sin_addr.s_addr < hi.getSockAddr4().sin_addr.s_addr;
        CHECK_EQ(lo < hi, expectLess);
        CHECK_EQ(lo > hi, !expectLess);
        // ports compare as stored: htons(256) = 0x0001 < htons(1) = 0x0100
        Address p256("5.5.5.5", 256), p1("5.5.5.5", 1);
        CHECK(p256 < p1 && p1 > p256);

        // assignment from a sockaddr_in rewrites the text (convertFromSockAddr)
        sockaddr_in sa;
        std::memset(&sa, 0, sizeof(sa));
        sa.sin_family = AF_INET;
        sa.sin_port = htons(9999);
        sa.sin_addr.s_addr = inet_addr("172.16.254.3");
        a = sa;
        CHECK_STR(a.getHostAddress(), "172.16.254.3");
        CHECK_EQ(a.getHostPort(), 9999);
        Address fromSa(sa);
        CHECK(fromSa == a);
        Address assigned;
        assigned = fromSa;
        CHECK(assigned == fromSa);
        assigned = assigned;                                    // self assignment is a no-op
        CHECK(assigned == fromSa);

        Address::HashFunction hf;
        Address::EqualFunction eq;
        CHECK_EQ(hf(a), a.hashFunction());
        CHECK(eq(a, fromSa) && !eq(a, b));

        // host name -> dotted decimal (loopback name resolves without a network)
        Address lh("localhost", 80);
        CHECK_STR(lh.getHostAddress(), "127.0.0.1");
        CHECK_EQ(lh.getHostPort(), 80);

        // 255.255.255.255 / big octets survive the %u.%u.%u.%u rewrite
        Address bc("255.255.255.255", 65535);
        CHECK_STR(bc.getHostAddress(), "255.255.255.255");
        CHECK_EQ(bc.getHostPort(), 65535);
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    // Sock / UdpSock
    // ---------------------------------------------------------------------------------------------------------------------------
    void testSock()
    {
        UdpSock s;
        CHECK(s.getHandle() != 0xFFFFFFFFu);
        CHECK_EQ(s.getMaxMessageSendSize(), 400u);
        CHECK(s.bind());
        CHECK(s.getBindAddress().getHostPort() != 0);
        CHECK_STR(s.getBindAddress().getHostAddress(), "0.0.0.0");

        // error text table: (WSA code, text start, resulting lastError)
        struct E { int code; const char *text; Sock::ErrorCodes err; };
        const E errors[] = {
            { WSAENOPROTOOPT, "Bad protocol option. An unknown, invalid or unsupported option or level was specified in a getsockopt or setsockopt call.", Sock::SOCK_NO_ERROR },
            { WSAENETDOWN, "The network subsystem has failed.", Sock::SOCK_NO_ERROR },
            { WSAEFAULT, "The buf parameter is not completely contained in a valid part of the user address space.", Sock::SOCK_NO_ERROR },
            { WSAENOTCONN, "The socket is not connected.", Sock::CONNECTION_FAILED },
            { WSAEINTR, "The (blocking) call was canceled through WSACancelBlockingCall.", Sock::SOCK_NO_ERROR },
            { WSAEINPROGRESS, "A blocking Windows Sockets 1.1 call is in progress, or the service provider is still processing a callback function.", Sock::SOCK_NO_ERROR },
            { WSAENETRESET, "The connection has been broken due to the keep-alive activity detecting a failure while the operation was in progress.", Sock::SOCK_NO_ERROR },
            { WSAENOTSOCK, "The descriptor is not a socket.", Sock::SOCK_NO_ERROR },
            { WSAEOPNOTSUPP, "MSG_OOB was specified, but the socket is not stream-style such as type SOCK_STREAM, out-of-band data is not supported in the communication domain associated with this socket, or the socket is unidirectional and supports only send operations.", Sock::SOCK_NO_ERROR },
            { WSAESHUTDOWN, "The socket has been shut down; it is not possible to recv on a socket after shutdown has been invoked with how set to SD_RECEIVE or SD_BOTH.", Sock::SOCK_NO_ERROR },
            { WSAEWOULDBLOCK, "The socket is marked as nonblocking and the receive operation would block.", Sock::SOCK_NO_ERROR },
            { WSAEMSGSIZE, "The message was too large to fit into the specified buffer and was truncated.", Sock::SOCK_NO_ERROR },
            { WSAEINVAL, "The socket has not been bound with bind, or an unknown flag was specified, or MSG_OOB was specified for a socket with SO_OOBINLINE enabled or (for byte stream sockets only) len was zero or negative.", Sock::SOCK_NO_ERROR },
            { WSAECONNABORTED, "The virtual circuit was terminated due to a time-out or other failure. The application should close the socket as it is no longer usable.", Sock::CONNECTION_RESET },
            { WSAETIMEDOUT, "The connection has been dropped because of a network failure or because the peer system failed to respond.", Sock::SOCK_NO_ERROR },
            { WSAECONNRESET, "The virtual circuit was reset by the remote side executing a \"hard\" or \"abortive\" close. The application should close the socket as it is no longer usable. On a UDP datagram socket this error would indicate that a previous send operation resulted in an ICMP \"Port Unreachable\" message.", Sock::CONNECTION_RESET },
            { WSAECONNREFUSED, "No connection could be made because the target machine actively refused it. This usually results from trying to connect to a service that is inactive on the foreign host - i.e. one with no server application running. ", Sock::CONNECTION_FAILED },
            { WSAEADDRINUSE, "An unknown socket error has occurred.", Sock::SOCK_NO_ERROR },
            { 0, "An unknown socket error has occurred.", Sock::SOCK_NO_ERROR },
        };
        for (size_t i = 0; i < sizeof(errors) / sizeof(errors[0]); ++i)
        {
            UdpSock probe;
            WSASetLastError(errors[i].code);
            CHECK_STR(probe.getLastError(), errors[i].text);
            CHECK_EQ(probe.getLastErrorCode(), errors[i].err);
        }

        // loopback datagram exchange
        UdpSock rx;
        CHECK(rx.bind(Address("127.0.0.1", 0)));
        const unsigned short port = rx.getBindAddress().getHostPort();
        CHECK(port != 0);
        CHECK(!rx.canRecv());
        UdpSock tx;
        const unsigned char msg[5] = { 1, 2, 3, 4, 5 };
        CHECK_EQ(tx.sendTo(Address("127.0.0.1", port), msg, 5), 5u);
        for (int i = 0; i < 100 && !rx.canRecv(); ++i)
            Sleep(5);
        CHECK(rx.canRecv());
        CHECK_EQ(rx.getInputBytesPending(), 5u);
        unsigned char buf[64];
        Address from;
        CHECK_EQ(rx.recvFrom(from, buf, sizeof(buf)), 5u);
        CHECK(std::memcmp(buf, msg, 5) == 0);
        CHECK_STR(from.getHostAddress(), "127.0.0.1");
        CHECK(!rx.canRecv());
        CHECK(tx.canSend());
        tx.enableBroadcast();                                  // must not throw / fail
        sockaddr_in peer;
        std::memset(&peer, 0, sizeof(peer));
        Sock::getPeerName(peer, tx.getHandle());                // unconnected datagram socket: leaves the structure untouched
        CHECK_EQ(peer.sin_port, 0);

        // recv on an empty non-blocking socket: SOCK_ERROR and WSAEWOULDBLOCK
        const unsigned int r = rx.recvFrom(from, buf, sizeof(buf));
        CHECK_EQ(r, SOCK_ERROR);
        CHECK_EQ(WSAGetLastError(), WSAEWOULDBLOCK);
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    // LogicalPacket / UdpMiscMT / createPacket
    // ---------------------------------------------------------------------------------------------------------------------------
    void testPackets()
    {
        const unsigned char a[3] = { 9, 8, 7 };
        const unsigned char b[2] = { 6, 5 };
        const LogicalPacket *p = LogicalPacket::CreateQuickLogicalPacket(a, 3, b, 2);
        CHECK_EQ(p->GetDataLen(), 5);
        const unsigned char expect[5] = { 9, 8, 7, 6, 5 };
        CHECK(std::memcmp(p->GetDataPtr(), expect, 5) == 0);
        p->AddRef();
        p->Release();
        p->Release();                                          // last reference -> deleted

        freshState();
        TestConnection c("", 0, NetworkSetupData());
        const LogicalPacket *q = c.createPacket(a, 3);          // no UdpManagerMT -> UdpMiscMT::CreateQuickLogicalPacket
        CHECK_EQ(q->GetDataLen(), 3);
        CHECK(std::memcmp(q->GetDataPtr(), a, 3) == 0);
        c.releasePacket(q);
        const LogicalPacket *m = UdpMiscMT::CreateQuickLogicalPacket(a, 3, b, 2);
        CHECK_EQ(m->GetDataLen(), 5);
        m->Release();
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    // ManagerHandler
    // ---------------------------------------------------------------------------------------------------------------------------
    void testManagerHandler()
    {
        freshState();
        ConfigSharedNetwork::installDefaults(0);
        ManagerHandler::resetTotalsForTesting();
        ManagerHandler *h = new ManagerHandler(0);
        CHECK_EQ(h->getCompressionRatio(), 1.0);
        CHECK_EQ(ManagerHandler::getTotalCompressionRatio(), 1.0);

        // compressible payload: flag byte 1
        std::vector<unsigned char> src(200, 'a');
        std::vector<unsigned char> enc(src.size() + 8), dec(600);
        int n = h->OnUserSuppliedEncrypt(0, enc.data(), src.data(), static_cast<int>(src.size()));
        CHECK(n > 1 && n < 200);
        CHECK_EQ(enc[static_cast<size_t>(n - 1)], 1);
        CHECK_EQ(h->getSendUncompressedByteCount(), 200);
        CHECK_EQ(h->getSendCompressedByteCount(), n);
        CHECK_EQ(ManagerHandler::getSendTotalUncompressedByteCount(), 200);
        CHECK_EQ(ManagerHandler::getSendTotalCompressedByteCount(), n);
        // reference compressor result must match what the handler stored
        std::vector<unsigned char> ref(src.size() + 8);
        const int rn = ZlibCompressor::compress(src.data(), 200, ref.data(), 200);
        CHECK_EQ(rn + 1, n);
        CHECK(std::memcmp(ref.data(), enc.data(), static_cast<size_t>(rn)) == 0);

        int m = h->OnUserSuppliedDecrypt(0, dec.data(), enc.data(), n);
        CHECK_EQ(m, 200);
        CHECK(std::memcmp(dec.data(), src.data(), 200) == 0);
        CHECK_EQ(h->getRecvCompressedByteCount(), n);
        CHECK_EQ(h->getRecvUncompressedByteCount(), 200);
        CHECK_EQ(ManagerHandler::getRecvTotalCompressedByteCount(), n);
        CHECK_EQ(ManagerHandler::getRecvTotalUncompressedByteCount(), 200);
        CHECK_EQ(h->getCompressionRatio(), static_cast<double>(400) / static_cast<double>(2 * n));
        CHECK_EQ(ManagerHandler::getTotalCompressionRatio(), static_cast<double>(400) / static_cast<double>(2 * n));

        // incompressible payload: stored raw, flag 0, result len + 1
        std::vector<unsigned char> rnd(64);
        uint32_t x = 12345;
        for (size_t i = 0; i < rnd.size(); ++i) { x = x * 1664525u + 1013904223u; rnd[i] = static_cast<unsigned char>(x >> 24); }
        std::vector<unsigned char> enc2(rnd.size() + 8);
        const int n2 = h->OnUserSuppliedEncrypt(0, enc2.data(), rnd.data(), 64);
        CHECK_EQ(n2, 65);
        CHECK_EQ(enc2[64], 0);
        CHECK(std::memcmp(enc2.data(), rnd.data(), 64) == 0);
        CHECK_EQ(h->OnUserSuppliedDecrypt(0, dec.data(), enc2.data(), n2), 64);
        CHECK(std::memcmp(dec.data(), rnd.data(), 64) == 0);

        // invalid flag byte: WarningStrictFatal text, -1, no counter change beyond the compressed byte count
        clearCapture();
        const int before = h->getRecvUncompressedByteCount();
        unsigned char bad[4] = { 1, 2, 3, 7 };
        CHECK_EQ(h->OnUserSuppliedDecrypt(0, dec.data(), bad, 4), -1);
        CHECK(anyReportContains("invalid compression bit in buffer"));
        CHECK_EQ(h->getRecvUncompressedByteCount(), before);
        // flag 1 on garbage -> inflate failure
        clearCapture();
        unsigned char garbage[5] = { 0x10, 0x20, 0x30, 0x40, 1 };
        CHECK_EQ(h->OnUserSuppliedDecrypt(0, dec.data(), garbage, 5), -1);
        CHECK(anyReportContains("Failed to decompress a compressed buffer"));

        // the Encrypt2/Decrypt2 pass-through of UdpManagerHandlerMT (are inherited, not overridden)
        unsigned char o[8];
        const unsigned char i8[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
        CHECK_EQ(h->UdpManagerHandlerMT::OnUserSuppliedEncrypt2(0, o, i8, 8), 8);
        CHECK(std::memcmp(o, i8, 8) == 0);
        CHECK_EQ(h->UdpManagerHandlerMT::OnUserSuppliedDecrypt2(0, o, i8, 5), 5);

        // statistics format used by Connection: ratio of exact integers at double precision (x87 53 bit)
        ManagerHandler::resetTotalsForTesting();
        h->Release();
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    // NetworkHandler statistics and dispatch
    // ---------------------------------------------------------------------------------------------------------------------------
    void testNetworkHandlerStats()
    {
        freshState();
        installConfig("packetCountWarnThreshold=2\nbyteCountWarnThreshold=100\nreportMessages=1\n");
        installFakeClock(1000);
        TestConnection c("", 0, NetworkSetupData());

        CHECK_EQ(NetworkHandler::getBytesSentThisFrame(), 0);
        CHECK_EQ(NetworkHandler::getPacketsSentThisFrame(), 0);
        c.send(bytes("hello"), true);
        c.send(bytes("worldwide"), false);
        CHECK_EQ(NetworkHandler::getBytesSentThisFrame(), 14);
        CHECK_EQ(NetworkHandler::getPacketsSentThisFrame(), 2);
        CHECK_EQ(NetworkHandler::getBytesReceivedThisFrame(), 0);

        // reportMessage: counts per message name
        NetworkHandler::reportMessage("MsgA", 10);
        NetworkHandler::reportMessage("MsgA", 5);
        NetworkHandler::reportMessage("MsgB", 1);
        const std::vector<std::pair<std::string, std::pair<int, int> > > counts = NetworkHandler::getMessageCountsForTesting();
        CHECK_EQ(counts.size(), static_cast<size_t>(2));
        CHECK(counts[0].first == "MsgA" && counts[0].second.first == 2 && counts[0].second.second == 15);
        CHECK(counts[1].first == "MsgB" && counts[1].second.first == 1 && counts[1].second.second == 1);

        // below both thresholds: nothing logged, counters cleared
        clearCapture();
        Probe::feed(&c, reinterpret_cast<const unsigned char *>("abcd"), 4);   // queued only
        NetworkHandler::clearBytesThisFrame();
        CHECK_EQ(NetworkHandler::getBytesSentThisFrame(), 0);
        CHECK_EQ(NetworkHandler::getPacketsSentThisFrame(), 0);
        CHECK_EQ(NetworkHandler::getPacketsReceivedThisFrame(), 0);
        CHECK_EQ(countLog("Network:Excessive"), 0);
        CHECK_EQ(countLog("Network:MessageCount"), 0);
        CHECK(NetworkHandler::getMessageCountsForTesting().empty());           // cleared every frame

        // above: 3 packets sent (> 2), bytes 120 (> 100): the four warnings, then the message counts
        c.send(bytes("0123456789"), true);
        c.send(bytes("0123456789"), true);
        c.send(bytes(std::string(100, 'x').c_str()), true);
        NetworkHandler::reportMessage("MsgC", 3);
        clearCapture();
        NetworkHandler::clearBytesThisFrame();
        CHECK_EQ(countLog("Network:ExcessivePackets:Send"), 1);
        CHECK_EQ(countLog("Network:ExcessivePackets:Recv"), 0);
        CHECK_EQ(countLog("Network:ExcessiveBytes:Send"), 1);
        CHECK_EQ(countLog("Network:ExcessiveBytes:Recv"), 0);
        const LogLine *l = findLog("Network:ExcessivePackets:Send");
        if (l)
            CHECK_STR(l->text, "packet send count (3 packets) for this frame exceeds warning threshold 2 defined as SharedNetwork/packetCountWarnThreshold");
        l = findLog("Network:ExcessiveBytes:Send");
        if (l)
            CHECK_STR(l->text, "byte send count (120 bytes) for this frame exceeds warning threshold 100 defined as SharedNetwork/byteCountWarnThreshold");
        l = findLog("Network:MessageCount");
        CHECK(l != 0);
        if (l)
            CHECK_STR(l->text, "[MsgC] - 1 messages, 3 total bytes");

        // receive side: dispatch accounting
        NetworkHandler::resetForTesting();
        TestConnection d("", 0, NetworkSetupData());
        Probe::feed(&d, reinterpret_cast<const unsigned char *>("xyz"), 3);
        Probe::feed(&d, reinterpret_cast<const unsigned char *>("12345"), 5);
        CHECK_EQ(NetworkHandler::getInputQueueSizeForTesting(), 2);
        NetworkHandler::dispatch();
        CHECK_EQ(NetworkHandler::getInputQueueSizeForTesting(), 0);
        CHECK_EQ(d.received.size(), static_cast<size_t>(2));
        CHECK(d.received[0] == std::vector<uint8_t>({ 'x', 'y', 'z' }));
        CHECK_EQ(NetworkHandler::getBytesReceivedThisFrame(), 8);
        CHECK_EQ(NetworkHandler::getPacketsReceivedThisFrame(), 2);

        // frame counter advances per clearBytesThisFrame
        const uint64_t f0 = Probe::frame();
        NetworkHandler::clearBytesThisFrame();
        CHECK_EQ(Probe::frame(), f0 + 1);

        // a watched connection that died before dispatch is skipped (Watcher nulled)
        NetworkHandler::resetForTesting();
        {
            TestConnection* e = new TestConnection("", 0, NetworkSetupData());
            Probe::feed(e, reinterpret_cast<const unsigned char *>("gone"), 4);
            delete e;
        }
        CHECK_EQ(NetworkHandler::getInputQueueSizeForTesting(), 1);
        NetworkHandler::dispatch();
        CHECK_EQ(NetworkHandler::getInputQueueSizeForTesting(), 0);

        Clock::remove();
        Clock::setPlatform(0);
        ConfigSharedNetwork::installDefaults(45000);
    }

    void testDispatchThrottle()
    {
        freshState();
        installConfig("networkHandlerDispatchThrottle=1\nnetworkHandlerDispatchThrottleTimeMilliseconds=50\nnetworkHandlerDispatchQueueSize=4\npacketSizeWarnThreshold=3\n");
        installFakeClock(0);
        TestConnection c("", 0, NetworkSetupData());
        for (int i = 0; i < 10; ++i)
        {
            unsigned char b[4] = { static_cast<unsigned char>('a' + i), 'x', 'y', 'z' };
            Probe::feed(&c, b, 4);
        }
        CHECK_EQ(NetworkHandler::getInputQueueSizeForTesting(), 10);
        // Every Clock::timeMs() call returns the same fake time, so elapsed (0) < 50: the throttle never trips and the queue drains; the
        // large packet warning fires for every 4 byte packet (3 < 4)
        clearCapture();
        NetworkHandler::dispatch();
        CHECK_EQ(NetworkHandler::getInputQueueSizeForTesting(), 0);
        CHECK_EQ(c.received.size(), static_cast<size_t>(10));
        CHECK(anyReportContains("large packet received (4 bytes) exceeds warning threshold 3 defined as SharedNetwork/packetSizeWarnThreshold"));

        // make the clock advance 100 ms on every read: the loop stops after the first packet once the queue is at or below the queue size (4)
        struct Ticking
        {
            static bool freq(int64_t *f) { *f = 1000; return true; }
            static bool counter(int64_t *v) { fakeNow() += 100; *v = fakeNow(); return true; }
            static void sleep(unsigned) {}
        };
        static const Clock::Platform ticking = { &Ticking::freq, &Ticking::counter, &Ticking::sleep };
        Clock::setPlatform(&ticking);
        c.received.clear();
        for (int i = 0; i < 10; ++i)
        {
            unsigned char b[2] = { static_cast<unsigned char>('a' + i), 'x' };
            Probe::feed(&c, b, 2);
        }
        NetworkHandler::dispatch();
        // while size > 4 the throttle is ignored (6 packets), then one more pass of the condition: elapsed >= 50 -> stop
        CHECK_EQ(c.received.size(), static_cast<size_t>(6));
        CHECK_EQ(NetworkHandler::getInputQueueSizeForTesting(), 4);
        NetworkHandler::dispatch();
        CHECK_EQ(c.received.size(), static_cast<size_t>(6));                   // second call: queue (4) is not above the limit and the clock has moved on -> nothing
        CHECK_EQ(NetworkHandler::getInputQueueSizeForTesting(), 4);
        Clock::setPlatform(&fakePlatform());
        Clock::remove();
        Clock::setPlatform(0);
        ConfigSharedNetwork::installDefaults(45000);
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    // Connection: statistics, deferred sends, TCP framing
    // ---------------------------------------------------------------------------------------------------------------------------
    void testConnectionStats()
    {
        freshState();
        installConfig("reportStatisticsInterval=1000\nreportMessages=0\n");
        installFakeClock(5000);
        TestConnection c("", 0, NetworkSetupData());
        c.describeConnection("unit");
        CHECK_STR(c.getConnectionDescription(), "unit");
        CHECK(c.getRemoteAddress().empty());
        CHECK_EQ(c.getRemotePort(), 0);
        CHECK(c.getUdpConnection() == 0);
        CHECK(c.getService() == 0);
        CHECK(c.getTcpClient() == 0);
        CHECK_EQ(c.getPendingBytes(), 0);
        CHECK_EQ(c.getLastSend(), 0);
        CHECK_EQ(c.getLastReceive(), 0);
        CHECK_EQ(c.getOldestUnacknowledgedAge(), 0);
        CHECK_EQ(c.getCongestionWindowSize(), 0);
        CHECK_EQ(c.getAckAveragePing(), 0);
        CHECK_EQ(c.getServerSyncStampShort(), 0);
        CHECK_EQ(c.getServerSyncStampLong(), 0u);

        // --- receive statistics: connection start 5000, report interval 1000 ms
        const std::string payload(500, 'p');
        Archive::ByteStream bs(reinterpret_cast<const uint8_t *>(payload.data()), payload.size());
        clearCapture();
        advance(500);                    // 5500: not > last report (5000) + 1000
        c.receive(bs);
        CHECK_EQ(countLog("Network:ConnectionStatsRecv"), 0);
        advance(1500);                   // 7000: > 6000
        c.receive(bs);
        // lifeTime = (7000-5000)/1000 = 2 s, reportTime = 2 s, interval bytes = 1000 -> current 500/s, peak 500, average 1000/2 = 500
        const LogLine *l = findLog("Network:ConnectionStatsRecv:");
        CHECK(l != 0);
        if (l)
        {
            CHECK_STR(l->channel, "Network:ConnectionStatsRecv::0");   // empty address, port 0
            CHECK_STR(l->text, "Current(500/sec), Average(500/sec), Peak(500/sec) Total Bytes(1000) Total Time(2)");
        }
        CHECK_EQ(c.received.size(), static_cast<size_t>(2));
        // sub-second report period: no division by zero, no log
        const int logsBefore = countLog("Network:ConnectionStatsRecv");
        advance(1001);                   // 8001: > 7000 + 1000, lifeTime 3 but reportTime (8001-7000)/1000 = 1
        c.receive(bs);
        CHECK_EQ(countLog("Network:ConnectionStatsRecv"), logsBefore + 1);
        l = findLog("Network:ConnectionStatsRecv:", static_cast<size_t>(1));
        if (l)
            CHECK_STR(l->text, "Current(500/sec), Average(500/sec), Peak(500/sec) Total Bytes(1500) Total Time(3)");

        // send statistics (reportSend(int)): packetSizeWarnThreshold applies only when reportInterval > 0
        NetworkHandler::resetForTesting();
        installConfig("reportStatisticsInterval=1000\npacketSizeWarnThreshold=100\n");
        TestConnection s("", 0, NetworkSetupData());
        clearCapture();
        Archive::ByteStream big(reinterpret_cast<const uint8_t *>(std::string(300, 'q').data()), 300);
        s.send(big, true);               // 300 > 100
        CHECK_EQ(countLog("Network:ExcessiveMessageSize"), 1);
        l = findLog("Network:ExcessiveMessageSize");
        if (l)
            CHECK_STR(l->text, "large packet (300 bytes) send request exceeds warning threshold 100 defined as SharedNetwork/packetSizeWarnThreshold");
        advance(3000);
        s.send(big, false);              // interval elapsed: 600 bytes over lifeTime (t - start)/1000
        l = findLog("Network:ConnectionStatsSend:");
        CHECK(l != 0);
        if (l)
        {
            CHECK_STR(l->channel, "Network:ConnectionStatsSend::0");
            CHECK_STR(l->text, "Current(200/sec), Average(200/sec), Peak(200/sec) Total Bytes(600) Total Time(3)");
        }

        // statistics are off when reportStatisticsInterval is 0: no ExcessiveMessageSize either
        NetworkHandler::resetForTesting();
        installConfig("reportStatisticsInterval=0\npacketSizeWarnThreshold=100\n");
        TestConnection z("", 0, NetworkSetupData());
        clearCapture();
        z.send(big, true);
        CHECK_EQ(countLog("Network:"), 0);

        Clock::remove();
        Clock::setPlatform(0);
        ConfigSharedNetwork::installDefaults(45000);
    }

    void testConnectionDeferred()
    {
        freshState();
        installConfig("logConnectionDeferredMessagesWarning=1\nlogConnectionDeferredMessagesWarningInterval=2\n");
        installFakeClock(100);
        TestConnection c("", 0, NetworkSetupData());
        c.describeConnection("deferred test");
        clearCapture();
        c.send(bytes("one"), true);
        CHECK_EQ(countLog("Connection"), 0);
        c.send(bytes("two"), true);          // 2 deferred, 2 % 2 == 0 -> logged
        CHECK_EQ(countLog("Connection"), 1);
        const LogLine *l = findLog("Connection");
        if (l)
        {
            CHECK(l->text.find("deferred message count(2) ") == 0);
            CHECK(l->text.find(":0 deferred test]") != std::string::npos);
        }
        c.send(bytes("three"), true);
        CHECK_EQ(countLog("Connection"), 1);
        const LogicalPacket *p = c.createPacket(reinterpret_cast<const unsigned char *>("pkt"), 3);
        c.sendSharedPacket(p, true);          // 4th deferred message -> 4 % 2 == 0
        CHECK_EQ(countLog("Connection"), 2);
        c.releasePacket(p);

        // removing(): sends are dropped once NetworkHandler::remove started (s_removing)
        Clock::remove();
        Clock::setPlatform(0);
        ConfigSharedNetwork::installDefaults(45000);
    }

    void testConnectionTcpFraming()
    {
        freshState();
        installConfig("");
        installFakeClock(0);
        clearCapture();
        TcpClient *t = new TcpClient("127.0.0.1", 1);                // the real transport (its session test is w21_04_tcp_test); here only recvRaw feeds the framing
        CHECK(t != 0);
        TestConnection c(0, t);
        CHECK(c.getTcpClient() == t);
        // framed stream: 4-byte little endian length, then payload
        const std::string m1 = "first message";
        const std::string m2 = "second";
        const unsigned int n1 = static_cast<unsigned int>(m1.size()), n2 = static_cast<unsigned int>(m2.size());
        std::vector<unsigned char> f1, f2;
        f1.insert(f1.end(), reinterpret_cast<const unsigned char *>(&n1), reinterpret_cast<const unsigned char *>(&n1) + 4);
        f1.insert(f1.end(), m1.begin(), m1.end());
        f2.insert(f2.end(), reinterpret_cast<const unsigned char *>(&n2), reinterpret_cast<const unsigned char *>(&n2) + 4);
        f2.insert(f2.end(), m2.begin(), m2.end());

        c.recvRaw(f1.data(), 0);                                      // length < 1: ignored
        CHECK_EQ(NetworkHandler::getInputQueueSizeForTesting(), 0);
        // A: header arrives whole (4 bytes) in front of a fragmented payload
        c.recvRaw(f1.data(), 4 + 5);                                  // header + 5 payload bytes: waits for the rest
        CHECK_EQ(NetworkHandler::getInputQueueSizeForTesting(), 0);
        c.recvRaw(f1.data() + 9, static_cast<int>(f1.size()) - 9);    // rest of message 1
        CHECK_EQ(NetworkHandler::getInputQueueSizeForTesting(), 1);
        // both messages in one read
        std::vector<unsigned char> both(f2);
        both.insert(both.end(), f1.begin(), f1.end());
        c.recvRaw(both.data(), static_cast<int>(both.size()));
        CHECK_EQ(NetworkHandler::getInputQueueSizeForTesting(), 3);
        NetworkHandler::dispatch();
        CHECK_EQ(c.received.size(), static_cast<size_t>(3));
        if (c.received.size() == 3)
        {
            CHECK(std::string(c.received[0].begin(), c.received[0].end()) == m1);
            CHECK(std::string(c.received[1].begin(), c.received[1].end()) == m2);
            CHECK(std::string(c.received[2].begin(), c.received[2].end()) == m1);
        }

        // B: the original's quirk: when fewer than 4 bytes of input remain it appends ALL of them to the header, even
        // if the header only needed fewer.  Header split 2 + 3 bytes puts the first payload byte into the header.
        c.received.clear();
        c.recvRaw(f1.data(), 2);
        c.recvRaw(f1.data() + 2, 3);                                  // header bytes 2,3 + payload[0]: header now holds 5 bytes
        c.recvRaw(f1.data() + 5, static_cast<int>(f1.size()) - 5);    // payload[1..12] (12 bytes) < expected 13: queued as input
        CHECK_EQ(NetworkHandler::getInputQueueSizeForTesting(), 0);
        c.recvRaw(f2.data(), 1);                                      // 1 more byte completes the 13 byte payload (the next header's first byte)
        CHECK_EQ(NetworkHandler::getInputQueueSizeForTesting(), 1);
        NetworkHandler::dispatch();
        CHECK_EQ(c.received.size(), static_cast<size_t>(1));
        if (c.received.size() == 1)
        {
            const std::string expect = m1.substr(1) + std::string(1, static_cast<char>(n2));
            CHECK(std::string(c.received[0].begin(), c.received[0].end()) == expect);
        }

        // sending over TCP goes to the transport (queued: the connect to port 1 never completes)
        c.send(bytes("tcp"), true);
        Clock::remove();
        Clock::setPlatform(0);
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    // disconnect bookkeeping
    // ---------------------------------------------------------------------------------------------------------------------------
    void testDisconnect()
    {
        freshState();
        installConfig("reportTcpDisconnects=1\n");
        installFakeClock(0);
        TestConnection *c = new TestConnection("", 0, NetworkSetupData());
        c->describeConnection("to be closed");
        clearCapture();
        c->disconnect();
        CHECK_STR(c->getDisconnectReason(), "Connection::disconnect explicitly called");
        const LogLine *l = findLog("Network");
        CHECK(l != 0);
        if (l)
            CHECK(l->text.find("Disconnect: ") == 0 && l->text.find(":0 to be closed]: Connection::disconnect explicitly called") != std::string::npos);
        CHECK_EQ(NetworkHandler::getDeferredDisconnectCountForTesting(), 1);
        c->disconnect();                 // already disconnecting: no second entry, no second log
        CHECK_EQ(NetworkHandler::getDeferredDisconnectCountForTesting(), 1);
        CHECK_EQ(countLog("Network"), 1);
        // update() runs the deferred disconnects: onConnectionClosed() then delete
        CHECK_EQ(Connection::getConnectionCountForTesting(), 1);
        NetworkHandler::update();
        CHECK_EQ(NetworkHandler::getDeferredDisconnectCountForTesting(), 0);
        CHECK_EQ(Connection::getConnectionCountForTesting(), 0);

        // the first reason sticks (setDisconnectReason ignores later calls)
        TestConnection *d = new TestConnection("", 0, NetworkSetupData());
        d->setDisconnectReason("first %d", 1);
        d->setDisconnectReason("second");
        CHECK_STR(d->getDisconnectReason(), "first 1");
        d->setDisconnecting();
        d->disconnect();                 // setDisconnecting() already set: returns at once
        CHECK_EQ(NetworkHandler::getDeferredDisconnectCountForTesting(), 0);
        delete d;

        // reportTcpDisconnects off: no log for a connection without a UDP session
        installConfig("reportTcpDisconnects=0\n");
        TestConnection *e = new TestConnection("", 0, NetworkSetupData());
        clearCapture();
        e->disconnect();
        CHECK_EQ(countLog("Network"), 0);
        NetworkHandler::update();

        // NetworkHandler::onTerminate(Connection*)
        TestConnection *f = new TestConnection("", 0, NetworkSetupData());
        NetworkHandler::onTerminate(f);
        CHECK_STR(f->getDisconnectReason(), "NetworkHandler::onTerminate called");
        NetworkHandler::onTerminate(static_cast<Connection *>(0));      // null is ignored
        NetworkHandler::update();

        // NetworkHandler::remove deletes every connection (Connection::remove) and, from then on, queues no deferred disconnects
        TestConnection *g = new TestConnection("", 0, NetworkSetupData());
        (void)g;
        NetworkHandler::remove();
        CHECK(NetworkHandler::removing());
        CHECK_EQ(Connection::getConnectionCountForTesting(), 0);
        TestConnection *h = new TestConnection("", 0, NetworkSetupData());
        h->disconnect();
        CHECK_EQ(NetworkHandler::getDeferredDisconnectCountForTesting(), 0);
        h->send(bytes("dropped"), true);                           // removing(): Connection::send returns at once
        CHECK_EQ(NetworkHandler::getPacketsSentThisFrame(), 0);
        delete h;
        NetworkHandler::resetForTesting();
        Clock::remove();
        Clock::setPlatform(0);
        ConfigSharedNetwork::installDefaults(45000);
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    // Events / UdpLibraryMT without sockets
    // ---------------------------------------------------------------------------------------------------------------------------
    void testEvents()
    {
        freshState();
        installConfig("useTcp=0\nuseNetworkThread=0\n");
        UdpLibraryMT::install();
        CHECK(!UdpLibraryMT::getUseNetworkThread());
        CHECK_EQ(Events::getIncomingEventCount(), 0);
        UdpLibraryMT::mainThreadUpdate();                               // empty queues: no-op
        UdpLibraryMT::networkThreadUpdate();
        UdpLibraryMT::remove();
        ConfigSharedNetwork::installDefaults(45000);
    }
}

int main()
{
    PerThreadData::install();
    installCapture();
    testConfig();
    testSetupData();
    testAddress();
    testSock();
    testPackets();
    testManagerHandler();
    testNetworkHandlerStats();
    testDispatchThrottle();
    testConnectionStats();
    testConnectionDeferred();
    testConnectionTcpFraming();
    testDisconnect();
    testEvents();
    std::printf("netconn_unit_test: %d checks, %d failures\n", checks(), failures());
    return failures() ? 1 : 0;
}
