// w21_04_tcp_test.cpp -- a Service and Connections talking over real TCP on 127.0.0.1 through TcpServer / TcpClient (the overlapped I/O
// transport of sharedNetwork) on top of Connection / Service / NetworkHandler.  Only 127.0.0.1 is contacted.
//
// Scenarios: (1) a session: sends made before the connect completes are kept and go out in order, a message larger than one receive buffer is reassembled,
// the server answers and broadcasts, the registries and reference counts are right; (2) the tcpMinimumFrame threshold sends at once; (3) keepalive frames
// (a zero length frame at most once per second) leave the stream intact; (4) a connect to a closed port ends the connection; (5) leaving.
#include "NetconnTest.h"
#include "PerThreadData.h"

#include "ByteStream.h"
#include "ConfigFile.h"
#include "ConfigSharedNetwork.h"
#include "Connection.h"
#include "ExitChain.h"
#include "NetworkHandler.h"
#include "NetworkSetupData.h"
#include "Service.h"
#include "TcpClient.h"

#include <winsock2.h>

#include <chrono>
#include <functional>
#include <thread>

using namespace NetconnTest;

namespace
{
    class TcpLoopConnection;

    std::vector<TcpLoopConnection *> &liveConnections()
    {
        static std::vector<TcpLoopConnection *> v;
        return v;
    }
    int g_destroyed = 0;
    int g_closedNotifications = 0;

    class TcpLoopConnection : public Connection
    {
    public:
        TcpLoopConnection(const std::string &a, unsigned short p, const NetworkSetupData &s) : Connection(a, p, s), opened(0), isServerSide(false)
        {
            liveConnections().push_back(this);
        }
        TcpLoopConnection(UdpConnectionMT *u, TcpClient *t) : Connection(u, t), opened(0), isServerSide(true)
        {
            liveConnections().push_back(this);
        }
        virtual ~TcpLoopConnection()
        {
            ++g_destroyed;
            for (size_t i = 0; i < liveConnections().size(); ++i)
                if (liveConnections()[i] == this)
                {
                    liveConnections().erase(liveConnections().begin() + static_cast<std::ptrdiff_t>(i));
                    break;
                }
        }
        virtual void onConnectionClosed() { ++g_closedNotifications; }
        virtual void onConnectionOpened() { ++opened; }
        virtual void onReceive(const Archive::ByteStream &bs) { received.push_back(std::vector<uint8_t>(bs.getBuffer(), bs.getBuffer() + bs.getSize())); }
        using Connection::onConnectionClosed;
        using Connection::onConnectionOpened;

        std::vector<std::vector<uint8_t> > received;
        int opened;
        bool isServerSide;
    };

    TcpLoopConnection *serverSide()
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
        return Archive::ByteStream(v.data(), v.size());
    }

    std::vector<uint8_t> vec(const Archive::ByteStream &b) { return std::vector<uint8_t>(b.getBuffer(), b.getBuffer() + b.getSize()); }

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

    void installConfig(const std::string &body)
    {
        ConfigFile c;
        c.loadString("[SharedNetwork]\n" + body, ".", "<test>");
        ConfigSharedNetwork::install(c, 45000);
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

    NetworkSetupData tcpSetup()
    {
        NetworkSetupData s;
        s.useTcp = true;
        return s;
    }

    NetworkSetupData serverSetup()
    {
        NetworkSetupData s;
        s.useTcp = true;
        s.port = 0;
        s.maxConnections = 4;
        return s;
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    void testSession()
    {
        std::printf("-- session\n");
        startUp("useTcp=1\n");
        Service *svc = new Service(ConnectionAllocator<TcpLoopConnection>(), serverSetup());
        const unsigned short port = svc->getBindPort();
        CHECK(port != 0);                                        // TcpServer::getBindPort: getsockname of the listening socket
        CHECK(!svc->getBindAddress().empty());

        TcpLoopConnection *client = new TcpLoopConnection("127.0.0.1", port, tcpSetup());
        TcpClient *tc = client->getTcpClient();
        CHECK(tc != 0);
        CHECK(client->getBindPort() != 0 && client->getBindPort() == tc->getBindPort() && client->getBindPort() != port);
        CHECK_EQ(tc->getRefCountForTesting(), 1);
        CHECK_EQ(TcpClient::getClientCountForTesting(), 2);      // the client and the accepted-flavour client the first AcceptEx waits on
        CHECK(tc->getRemoteAddress().empty() && tc->getRemotePort() == 0);   // the object stores no remote address

        // sends made before the connect completes wait in the pending stream (4 byte length + data each), then go out in order
        const int count = 12;
        std::vector<Archive::ByteStream> sent;
        for (int i = 0; i < count; ++i)
            sent.push_back(payload(i, 8 + (i * 29) % 150));
        sent.push_back(payload(count, 3000));                    // larger than the 0x400 byte receive buffer: reassembled from several receives
        sent.push_back(payload(count + 1, 1));
        for (size_t i = 0; i < sent.size(); ++i)
            client->send(sent[i], true);
        CHECK(!tc->isConnectedForTesting());
        CHECK(tc->getPendingSendSizeForTesting() > 0);

        CHECK(pump(10000, [&]() { return serverSide() && serverSide()->received.size() >= sent.size(); }));
        TcpLoopConnection *srv = serverSide();
        CHECK(srv != 0);
        CHECK(tc->isConnectedForTesting());
        CHECK_EQ(client->opened, 1);                             // Connection::onConnectionOpened through vtable slot 5
        if (srv)
        {
            CHECK_EQ(srv->received.size(), sent.size());
            bool ordered = srv->received.size() == sent.size();
            for (size_t i = 0; ordered && i < sent.size(); ++i)
                ordered = srv->received[i] == vec(sent[i]);
            CHECK(ordered);
            CHECK_EQ(srv->opened, 1);
            CHECK(srv->getService() == svc);
            CHECK_EQ(svc->getConnectionCountForTesting(), 1);
            CHECK(srv->getTcpClient() != 0 && srv->getTcpClient()->isConnectedForTesting());
            CHECK_EQ(srv->getTcpClient()->getRefCountForTesting(), 1);   // the server's own reference was released after the Connection took one
            CHECK(srv->getRemoteAddress().empty() && srv->getRemotePort() == 0);
            CHECK_EQ(TcpClient::getClientCountForTesting(), 3);          // the client, the accepted client and the next AcceptEx socket
        }

        // server -> client: Connection::send, Service::broadcast
        Archive::ByteStream b1 = payload(100, 40), b2 = payload(101, 5000);
        if (srv)
            srv->send(b1, true);
        svc->broadcast(b2, true);
        CHECK(pump(10000, [&]() { return client->received.size() >= 2; }));
        if (client->received.size() >= 2)
        {
            CHECK(client->received[0] == vec(b1));
            CHECK(client->received[1] == vec(b2));
        }

        // client -> server again on an established connection
        client->send(payload(200, 17), true);
        CHECK(pump(10000, [&]() { return srv && srv->received.size() >= sent.size() + 1; }));
        if (srv && srv->received.size() == sent.size() + 1)
            CHECK(srv->received.back() == vec(payload(200, 17)));

        // leaving: deleting the client connection destroys its TcpClient
        delete client;
        pump(100, []() { return false; });
        CHECK(TcpClient::getClientCountForTesting() == 2);
        delete svc;
        shutDown();
        CHECK(liveConnections().empty());
        CHECK_EQ(TcpClient::getClientCountForTesting(), 0);
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    void testMinimumFrame()
    {
        std::printf("-- tcpMinimumFrame\n");
        startUp("useTcp=1\ntcpMinimumFrame=16\n");
        CHECK_EQ(ConfigSharedNetwork::getTcpMinimumFrame(), 16);
        Service *svc = new Service(ConnectionAllocator<TcpLoopConnection>(), serverSetup());
        TcpLoopConnection *client = new TcpLoopConnection("127.0.0.1", svc->getBindPort(), tcpSetup());
        TcpClient *tc = client->getTcpClient();
        CHECK(pump(10000, [&]() { return tc->isConnectedForTesting() && serverSide(); }));
        // 4 + 100 >= 16: the pending stream goes out inside send, not at the end of the frame
        client->send(payload(1, 100), true);
        CHECK_EQ(tc->getPendingSendSizeForTesting(), 0);
        // 4 + 2 < 16: kept until the frame's flushPendingWrites
        client->send(payload(2, 2), true);
        CHECK_EQ(tc->getPendingSendSizeForTesting(), 6);
        TcpClient::flushPendingWrites();
        CHECK_EQ(tc->getPendingSendSizeForTesting(), 0);
        CHECK(pump(10000, [&]() { return serverSide() && serverSide()->received.size() >= 2; }));
        if (serverSide() && serverSide()->received.size() >= 2)
        {
            CHECK(serverSide()->received[0] == vec(payload(1, 100)));
            CHECK(serverSide()->received[1] == vec(payload(2, 2)));
        }
        // a zero length send is ignored (tests the length)
        client->send(Archive::ByteStream(), true);
        CHECK_EQ(tc->getPendingSendSizeForTesting(), 0);
        delete client;
        delete svc;
        shutDown();
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    void testKeepalive()
    {
        std::printf("-- keepalive\n");
        startUp("useTcp=1\n");
        Service *svc = new Service(ConnectionAllocator<TcpLoopConnection>(), serverSetup());
        TcpLoopConnection *client = new TcpLoopConnection("127.0.0.1", svc->getBindPort(), tcpSetup());
        TcpClient *tc = client->getTcpClient();
        CHECK(pump(10000, [&]() { return tc->isConnectedForTesting() && serverSide(); }));
        Clock::remove();
        installFakeClock(100000);
        client->send(payload(1, 30), true);                      // stamps the last send time with the frame time
        TcpClient::flushPendingWrites();
        advance(900);
        tc->checkKeepalive();                                    // 900 ms: not yet
        CHECK_EQ(tc->getPendingSendSizeForTesting(), 0);
        advance(200);
        tc->checkKeepalive();                                    // 1100 ms: a zero length frame (4 bytes)
        CHECK_EQ(tc->getPendingSendSizeForTesting(), 4);
        tc->checkKeepalive();                                    // the stamp moved: nothing more
        CHECK_EQ(tc->getPendingSendSizeForTesting(), 4);
        TcpClient::flushPendingWrites();
        client->send(payload(2, 30), true);
        TcpClient::flushPendingWrites();
        Clock::remove();
        Clock::setPlatform(0);
        Clock::install(false, false);
        // the zero length frame is swallowed between the two payloads
        CHECK(pump(10000, [&]() { return serverSide() && serverSide()->received.size() >= 2; }));
        if (serverSide())
        {
            CHECK_EQ(serverSide()->received.size(), static_cast<size_t>(2));
            if (serverSide()->received.size() == 2)
            {
                CHECK(serverSide()->received[0] == vec(payload(1, 30)));
                CHECK(serverSide()->received[1] == vec(payload(2, 30)));
            }
        }
        delete client;
        delete svc;
        shutDown();
    }

    // ---------------------------------------------------------------------------------------------------------------------------
    void testRefused()
    {
        std::printf("-- connect to a closed port\n");
        startUp("useTcp=1\n");
        // a port that is free right now: bind a socket, read its port, close it
        SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in a;
        std::memset(&a, 0, sizeof(a));
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        bind(s, reinterpret_cast<sockaddr *>(&a), sizeof(a));
        int len = sizeof(a);
        getsockname(s, reinterpret_cast<sockaddr *>(&a), &len);
        const unsigned short deadPort = ntohs(a.sin_port);
        closesocket(s);

        const int closedBefore = g_closedNotifications, destroyedBefore = g_destroyed;
        TcpLoopConnection *client = new TcpLoopConnection("127.0.0.1", deadPort, tcpSetup());
        client->send(payload(1, 10), true);
        // FD_CONNECT with an error: TcpClient::onDisconnected -> NetworkHandler::onTerminate; the deferred disconnect closes and deletes the connection
        CHECK(pump(15000, [&]() { return g_destroyed > destroyedBefore; }));
        CHECK_EQ(g_closedNotifications, closedBefore + 1);
        CHECK(liveConnections().empty());
        shutDown();
    }
}

int main()
{
    PerThreadData::install();
    installCapture();
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    testSession();
    testMinimumFrame();
    testKeepalive();
    testRefused();
    std::printf("w21_04_tcp_test: %d checks, %d failures\n", checks(), failures());
    return failures() ? 1 : 0;
}
