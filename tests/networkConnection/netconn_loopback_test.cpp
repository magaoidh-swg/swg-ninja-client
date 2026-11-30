// netconn_loopback_test.cpp -- a Service and Connections talking over real UDP on 127.0.0.1 through the sharedNetwork
// layer (Connection / Service / NetworkHandler / ConnectionHandler / ManagerHandler / UdpManagerMT / UdpConnectionMT / Events) on top of
// the repository's UdpLibrary.  Only 127.0.0.1 is ever contacted.
//
// Scenarios: (1) direct mode (no network thread): deferred sends flushed on connect, ordering, fragmentation, broadcast, statistics hooks,
// backlog logging, orderly disconnect, overflow disconnect; (2) the same with compression negotiated by the Service; (3) network thread mode
// (Events queues, flushAndConfirmAllData).
#include "NetconnTest.h"
#include "PerThreadData.h"

#include "ByteStream.h"
#include "ConfigFile.h"
#include "ConfigSharedNetwork.h"
#include "Connection.h"
#include "Events.h"
#include "ExitChain.h"
#include "ManagerHandler.h"
#include "NetworkHandler.h"
#include "NetworkSetupData.h"
#include "Service.h"
#include "UdpConnectionMT.h"
#include "UdpLibraryMT.h"

#include <winsock2.h>

#include <chrono>
#include <functional>
#include <thread>

using namespace NetconnTest;

namespace
{
    class LoopConnection;

    std::vector<LoopConnection *> &liveConnections()
    {
        static std::vector<LoopConnection *> v;
        return v;
    }

    class LoopConnection : public Connection
    {
    public:
        LoopConnection(const std::string &a, unsigned short p, const NetworkSetupData &s) : Connection(a, p, s), opened(0), closed(0), isServerSide(false)
        {
            liveConnections().push_back(this);
        }
        LoopConnection(UdpConnectionMT *u, TcpClient *t) : Connection(u, t), opened(0), closed(0), isServerSide(true)
        {
            liveConnections().push_back(this);
        }
        virtual ~LoopConnection()
        {
            for (size_t i = 0; i < liveConnections().size(); ++i)
                if (liveConnections()[i] == this)
                {
                    liveConnections().erase(liveConnections().begin() + static_cast<std::ptrdiff_t>(i));
                    break;
                }
        }
        virtual void onConnectionClosed() { ++closed; }
        virtual void onConnectionOpened() { ++opened; }
        virtual void onReceive(const Archive::ByteStream &bs) { received.push_back(std::vector<uint8_t>(bs.getBuffer(), bs.getBuffer() + bs.getSize())); }
        using Connection::onConnectionClosed;
        using Connection::onConnectionOpened;
        UdpConnectionMT *udp() { return udpConnection; }

        std::vector<std::vector<uint8_t> > received;
        int opened;
        int closed;
        bool isServerSide;
    };

    LoopConnection *serverSide()
    {
        for (size_t i = 0; i < liveConnections().size(); ++i)
            if (liveConnections()[i]->isServerSide)
                return liveConnections()[i];
        return 0;
    }

    Archive::ByteStream payload(int index, int size)
    {
        std::vector<uint8_t> v(static_cast<size_t>(size));
        for (int i = 0; i < size; ++i)
            v[static_cast<size_t>(i)] = static_cast<uint8_t>(index * 31 + i * 7 + 1);
        v[0] = static_cast<uint8_t>(1 + index % 200);           // application packets must not start with 0
        return Archive::ByteStream(v.data(), v.size());
    }

    std::vector<uint8_t> vec(const Archive::ByteStream &b)
    {
        return std::vector<uint8_t>(b.getBuffer(), b.getBuffer() + b.getSize());
    }

    bool pump(int ms, const std::function<bool()> &done)
    {
        const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        while (std::chrono::steady_clock::now() < end)
        {
            Clock::update();
            NetworkHandler::update();
            NetworkHandler::dispatch();
            if (done())
                return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return false;
    }

    void installConfig(const std::string &body, int clockSyncDelay = 45000)
    {
        ConfigFile c;
        c.loadString("[SharedNetwork]\n" + body, ".", "<test>");
        ConfigSharedNetwork::install(c, clockSyncDelay);
    }

    void startUp(const std::string &config)
    {
        NetworkHandler::resetForTesting();
        clearCapture();
        installConfig(config);
        Clock::setPlatform(0);
        Clock::install(false, false);
        NetworkHandler::install();
    }

    void shutDown()
    {
        NetworkHandler::remove();
        Clock::remove();
        NetworkHandler::resetForTesting();
        ConfigSharedNetwork::installDefaults(45000);
    }

    NetworkSetupData clientSetup()
    {
        NetworkSetupData s;
        s.useTcp = false;
        return s;
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    void testSession(bool compress, bool threaded)
    {
        std::printf("-- session: compress=%d networkThread=%d\n", compress ? 1 : 0, threaded ? 1 : 0);
        startUp(std::string("useTcp=0\nuseNetworkThread=") + (threaded ? "1" : "0") + "\nlogBackloggedPacketThreshold=1\nnetworkThreadSleepTimeMs=1\n");
        CHECK_EQ(UdpLibraryMT::getUseNetworkThread(), threaded);
        CHECK_EQ(UdpLibraryMT::isNetworkThreadRunning(), threaded);

        NetworkSetupData ss;
        ss.useTcp = false;
        ss.port = 0;
        ss.compress = compress;
        ss.maxConnections = 4;
        Service *svc = new Service(ConnectionAllocator<LoopConnection>(), ss);
        const unsigned short port = svc->getBindPort();
        CHECK(port != 0);
        CHECK(!NetworkHandler::isPortReserved(port));
        CHECK_EQ(NetworkHandler::getServiceCountForTesting(), 1);
        CHECK_EQ(NetworkHandler::getUdpManagerCountForTesting(), 1);
        CHECK(!svc->getBindAddress().empty());

        // --- client: sends before the handshake completes are deferred and flushed in order on connect
        LoopConnection *client = new LoopConnection("127.0.0.1", port, clientSetup());
        client->describeConnection("loopback client");
        CHECK(client->udp() != 0);
        CHECK_EQ(client->getRemotePort(), port);
        CHECK_STR(client->getRemoteAddress(), "127.0.0.1");
        CHECK(client->getBindPort() != 0);
        CHECK_EQ(NetworkHandler::getUdpManagerCountForTesting(), 2);

        const int count = 20;
        std::vector<Archive::ByteStream> sent;
        for (int i = 0; i < count; ++i)
            sent.push_back(payload(i, 8 + (i * 29) % 150));
        sent.push_back(payload(count, 3000));                       // fragmented on the wire
        for (size_t i = 0; i < sent.size(); ++i)
            client->send(sent[i], true);
        const unsigned char sharedBytes[14] = { 0x05, 's', 'h', 'a', 'r', 'e', 'd', '-', 'p', 'a', 'c', 'k', 'e', 't' };
        const LogicalPacket *shared = client->createPacket(sharedBytes, 14);
        client->sendSharedPacket(shared, true);
        client->releasePacket(shared);

        CHECK(pump(15000, [&]() { return serverSide() && serverSide()->received.size() >= sent.size() + 1; }));
        // the network thread applies ConfigSharedNetwork::getNetworkThreadPriority (default 3) through a priority
        // table: 3 -> 2 == THREAD_PRIORITY_HIGHEST; the value is what GetThreadPriority reported inside the thread
        if (threaded)
            CHECK_EQ(UdpLibraryMT::getNetworkThreadPriorityForTesting(), 2);
        LoopConnection *srv = serverSide();
        CHECK(srv != 0);
        if (srv)
        {
            CHECK_EQ(srv->received.size(), sent.size() + 1);
            bool ordered = srv->received.size() == sent.size() + 1;
            for (size_t i = 0; ordered && i < sent.size(); ++i)
                ordered = srv->received[i] == vec(sent[i]);
            CHECK(ordered);
            if (srv->received.size() == sent.size() + 1)
                CHECK(srv->received.back() == std::vector<uint8_t>(sharedBytes, sharedBytes + 14));
            CHECK_EQ(srv->opened, 1);
            CHECK_STR(srv->getRemoteAddress(), "127.0.0.1");
            CHECK(srv->getService() == svc);
            CHECK_EQ(svc->getConnectionCountForTesting(), 1);
            CHECK(srv->getRemotePort() != 0);
        }
        CHECK_EQ(client->received.size(), static_cast<size_t>(0));
        CHECK_EQ(client->opened, 1);                              // ConnectionHandler::OnConnectComplete -> NetworkHandler::onConnect -> onConnectionOpened()

        // negotiated parameters: crc bytes from the Service's config, compression/xor when the Service asked for them
        if (client->udp())
        {
            const UdpConnectionConfig &cfg = client->udp()->getUdpConnection()->GetConfig();
            CHECK_EQ(cfg.crcBytes, 2);
            CHECK_EQ(cfg.encryptMethod[0] == cEncryptMethodUserSupplied, compress);
            CHECK_EQ(cfg.encryptMethod[1] == cEncryptMethodXor, compress);
            CHECK(client->udp()->GetStatus() == UdpConnection::cStatusConnected);
            char ip[32];
            client->udp()->GetDestinationIp().GetAddress(ip);
            CHECK_STR(ip, "127.0.0.1");
            CHECK_EQ(client->udp()->GetDestinationPort(), static_cast<int>(port));
        }

        // --- server -> client: Service::broadcast and Connection::send, reliable
        Archive::ByteStream b1 = payload(100, 40), b2 = payload(101, 4000);
        svc->broadcast(b1, true);
        if (srv)
            srv->send(b2, true);
        CHECK(pump(15000, [&]() { return client->received.size() >= 2; }));
        if (client->received.size() >= 2)
        {
            CHECK(client->received[0] == vec(b1));
            CHECK(client->received[1] == vec(b2));
        }

        // --- pending bytes and the backlog log (threshold 1): a big reliable message the peer has not acknowledged yet
        if (!threaded && srv)
        {
            clearCapture();
            srv->send(payload(102, 6000), true);
            CHECK(srv->getPendingBytes() > 1);
            NetworkHandler::clearBytesThisFrame();                       // logs "Backlog:" for connections above the threshold
            bool found = false;
            for (size_t i = 0; i < logLines().size(); ++i)
                if (logLines()[i].channel == "Network" && logLines()[i].text.compare(0, 8, "Backlog:") == 0)
                {
                    found = true;
                    CHECK(logLines()[i].text.find("Backlog:127.0.0.1:") == 0);
                    CHECK(logLines()[i].text.find("] bytes still pending, congestion window size=") != std::string::npos);
                    CHECK(logLines()[i].text.find("lastSend=") != std::string::npos && logLines()[i].text.find("lastReceive=") != std::string::npos);
                }
            CHECK(found);
            CHECK(pump(15000, [&]() { return client->received.size() >= 3; }));
        }

        // --- NetworkHandler::flushAndConfirmAll: with a network thread the server manager is serviced by the thread
        if (threaded && srv)
        {
            srv->send(payload(103, 5000), true);
            NetworkHandler::flushAndConfirmAll();                        // returns once every pending byte has been acknowledged
            CHECK_EQ(srv->getPendingBytes(), 0);
            CHECK(pump(15000, [&]() { return client->received.size() >= 3; }));
        }

        // --- orderly disconnect from the client: the server connection is closed and unregistered from the Service
        client->disconnect();
        CHECK(client->udp() == 0);
        CHECK_STR(client->getDisconnectReason(), "Connection::disconnect explicitly called");
        CHECK(pump(15000, [&]() { return svc->getConnectionCountForTesting() == 0; }));
        CHECK_EQ(svc->getConnectionCountForTesting(), 0);

        delete svc;
        pump(200, []() { return false; });
        shutDown();
        CHECK(liveConnections().empty());
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    void testOverflow()
    {
        std::printf("-- overflow disconnect\n");
        startUp("useTcp=0\n");
        // a UDP port nobody listens on (bound by a plain socket that never answers)
        SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
        sockaddr_in a;
        std::memset(&a, 0, sizeof(a));
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        bind(s, reinterpret_cast<sockaddr *>(&a), sizeof(a));
        int len = sizeof(a);
        getsockname(s, reinterpret_cast<sockaddr *>(&a), &len);
        const unsigned short deadPort = ntohs(a.sin_port);

        LoopConnection *c = new LoopConnection("127.0.0.1", deadPort, clientSetup());
        c->setOverflowLimit(100);
        clearCapture();
        c->send(payload(1, 60), true);                   // 0 pending + 0 deferred + 60 <= 100
        CHECK(!anyReportContains("overflowing"));
        c->send(payload(2, 60), true);                   // 60 deferred + 60 > 100: onConnectionOverflowing -> Warning + disconnect
        CHECK(anyReportContains("Connection with 127.0.0.1 is overflowing. There are 120 bytes pending! The overflow limit is set to 100"));
        CHECK_STR(c->getDisconnectReason(), "Connection::onConnectionOverflowing called");
        CHECK(c->udp() == 0);
        CHECK_EQ(NetworkHandler::getDeferredDisconnectCountForTesting(), 1);
        NetworkHandler::update();                        // deferred disconnect: onConnectionClosed(), delete
        CHECK(liveConnections().empty());
        closesocket(s);
        shutDown();
    }
}

int main()
{
    PerThreadData::install();
    installCapture();
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    testSession(false, false);
    testSession(true, false);
    testSession(false, true);
    testSession(true, true);
    testOverflow();
    std::printf("netconn_loopback_test: %d checks, %d failures\n", checks(), failures());
    return failures() ? 1 : 0;
}
