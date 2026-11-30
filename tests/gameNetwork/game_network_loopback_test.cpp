// game_network_loopback_test.cpp -- the GameNetwork hub with its REAL connections: ConnectionServerConnection and LoginConnection talk over real UDP on 127.0.0.1 to a
// Service (the sharedNetwork layer) that plays the connection server / login server.  Only 127.0.0.1 is ever contacted.
//
// Checked against the behaviour of the original client: the ClientIdMsg that ConnectionServerConnection::onConnectionOpened sends first, the LagRequest of the
// probe and the LagReports answering the lag responses, the LoginClientId of LoginConnection::onConnectionOpened, the
// state messages of GameNetwork, GameNetwork::send / setSceneChannel, the server messages ParametersMessage
// and CmdStartScene, and the unreliable send throttle of GameNetworkConnection with a controlled clock.
#include "TestHarness.h"
#include "PerThreadData.h"

#include "ByteStream.h"
#include "ClientGameNetworkConnection.h"
#include "ClientLoginMessages.h"
#include "ClientObjectExternals.h"
#include "Clock.h"
#include "ConfigFile.h"
#include "ConfigSharedNetwork.h"
#include "Connection.h"
#include "ConnectionServerConnection.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "GameNetwork.h"
#include "GameNetworkExternals.h"
#include "GameNetworkMessage.h"
#include "LoginConnection.h"
#include "LoginMessages.h"
#include "Message.h"
#include "NetworkHandler.h"
#include "NetworkSetupData.h"
#include "Service.h"
#include "Transceiver.h"
#include "UdpConnectionMT.h"

#include <winsock2.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <thread>
#include <vector>

namespace
{
    // the connection server / login server side of the test
    class ServerConnection;
    std::vector<ServerConnection *> &servers()
    {
        static std::vector<ServerConnection *> v;
        return v;
    }
    class ServerConnection : public Connection
    {
    public:
        ServerConnection(UdpConnectionMT *u, TcpClient *t) : Connection(u, t), opened(0), closed(0) { servers().push_back(this); }
        virtual ~ServerConnection()
        {
            for (size_t i = 0; i < servers().size(); ++i)
                if (servers()[i] == this)
                {
                    servers().erase(servers().begin() + static_cast<std::ptrdiff_t>(i));
                    break;
                }
        }
        virtual void onConnectionClosed() { ++closed; }
        virtual void onConnectionOpened() { ++opened; }
        virtual void onReceive(const Archive::ByteStream &bs) { received.push_back(std::vector<uint8_t>(bs.getBuffer(), bs.getBuffer() + bs.getSize())); }
        using Connection::onConnectionClosed;
        using Connection::onConnectionOpened;
        std::vector<std::vector<uint8_t> > received;
        int opened, closed;
    };

    std::vector<uint8_t> bytesOf(const Archive::ByteStream &b) { return std::vector<uint8_t>(b.getBuffer(), b.getBuffer() + b.getSize()); }
    std::vector<uint8_t> packed(const GameNetworkMessage &m) { return bytesOf(m.pack()); }
    uint32_t typeOf(const std::vector<uint8_t> &m)
    {
        uint16_t count = 0;
        uint32_t type = 0;
        GameNetworkMessage::peekHeader(m.data(), m.size(), count, type);
        return type;
    }

    bool pump(int ms, const std::function<bool()> &done)
    {
        const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        while (std::chrono::steady_clock::now() < end)
        {
            Clock::update();
            GameNetwork::update();   // NetworkHandler::update / dispatch, the throttle reset, the lag probe
            if (done())
                return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return false;
    }

    struct StateSink
    {
        std::vector<bool> login, connection;
        void onLogin(const bool &v) { login.push_back(v); }
        void onConnection(const bool &v) { connection.push_back(v); }
    };

    int64_t g_fakeTime = 0;
    int64_t fakeTime() { return g_fakeTime; }

    struct SceneRecord
    {
        int created;
        std::string name;
        SceneRecord() : created(0) {}
    };
    SceneRecord &scene() { static SceneRecord s; return s; }
    bool hookLeave() { return false; }
    bool hookCreate(const std::string &name, const NetworkId &, const std::string &, const Vector &, float, bool)
    {
        ++scene().created;
        scene().name = name;
        return true;
    }

    // ------------------------------------------------------------------------------------------------------------------------------
    void run()
    {
        std::printf("-- ConnectionServerConnection / LoginConnection over UDP on 127.0.0.1\n");
        NetworkHandler::resetForTesting();
        {
            ConfigFile c;
            c.loadString("[SharedNetwork]\nuseTcp=0\nuseNetworkThread=0\n", ".", "<test>");
            ConfigSharedNetwork::install(c, 45000);
        }
        Clock::setPlatform(0);
        Clock::install(false, false);
        NetworkHandler::install();

        GameNetworkExternals::resetHooks();
        GameNetworkExternals::Hooks &hooks = GameNetworkExternals::hooks();
        hooks.config.loginClientId = "cfgUser";
        hooks.config.loginClientPassword = "cfgPass";
        hooks.config.lagRequestDelay = 40;
        hooks.config.lagReportThreshold = 0;
        hooks.config.gameBitsToClear = 7;
        hooks.leaveGroundScene = &hookLeave;
        hooks.createGroundScene = &hookCreate;
        ClientObjectExternals::resetHooks();
        ConnectionServerConnection::resetLagReportThresholdForTesting();
        ClientGameNetworkConnection::install();
        GameNetwork::install();

        MessageDispatch::Callback cb;
        StateSink sink;
        cb.connect(sink, &StateSink::onLogin, static_cast<GameNetwork::Messages::LoginServerConnectionChanged *>(0));
        cb.connect(sink, &StateSink::onConnection, static_cast<GameNetwork::Messages::ConnectionServerConnectionChanged *>(0));

        NetworkSetupData serviceSetup;
        serviceSetup.useTcp = false;
        serviceSetup.port = 0;
        serviceSetup.maxConnections = 4;
        Service *svc = new Service(ConnectionAllocator<ServerConnection>(), serviceSetup);
        const unsigned short port = svc->getBindPort();
        CHECK(port != 0);

        // the login token the connection server connection presents (as LoginConnection's server would have sent it)
        {
            MessageDispatch::Emitter emitter;
            Archive::ByteStream token;
            const uint8_t bytes[6] = {0x10, 0x20, 0x30, 0x40, 0x50, 0xee};
            token.put(bytes, 6);
            const LoginClientToken t(token, 777, "tokenUser");
            GameMessageEnvelope envelope(t);
            emitter.emitMessage(envelope);
        }
        CHECK_EQ(GameNetwork::getLoginTokenLength(), static_cast<uint16_t>(6));

        // ---- the connection server connection
        GameNetwork::connectConnectionServer("127.0.0.1", port, "LoopCluster");
        CHECK(GameNetwork::isConnectedToConnectionServer());
        CHECK(pump(15000, [&]() { return !servers().empty() && servers()[0]->received.size() >= 2; }));
        ServerConnection *srv = servers().empty() ? 0 : servers()[0];
        CHECK(srv != 0);
        if (!srv)
            return;
        if (std::getenv("GN_TRACE"))
            for (size_t i = 0; i < srv->received.size(); ++i)
            {
                std::printf("received[%u] type %08x size %u:", static_cast<unsigned>(i), typeOf(srv->received[i]), static_cast<unsigned>(srv->received[i].size()));
                for (size_t k = 0; k < srv->received[i].size() && k < 48; ++k)
                    std::printf(" %02x", srv->received[i][k]);
                std::printf("\n");
            }
        // the ClientIdMsg(gameBitsToClear, login token, network version).  GameNetwork::update runs the lag probe every frame, also
        // before the connection is open, so the LagRequests of the probe (the configured delay is only 40 ms here) may be ahead of it in the deferred queue.
        {
            Archive::ByteStream token;
            const uint8_t bytes[6] = {0x10, 0x20, 0x30, 0x40, 0x50, 0xee};
            token.put(bytes, 6);
            const ClientIdMsg expected(7, token, kNetworkVersionId);
            size_t clientIdIndex = srv->received.size();
            for (size_t i = 0; i < srv->received.size(); ++i)
                if (srv->received[i] == packed(expected))
                {
                    clientIdIndex = i;
                    break;
                }
            CHECK(clientIdIndex < srv->received.size());
            for (size_t i = 0; i < clientIdIndex; ++i)
                CHECK(srv->received[i] == packed(GameNetworkMessage("LagRequest")));
            CHECK(clientIdIndex <= 1);
        }
        CHECK_STR(GameNetwork::getCentralServerName().c_str(), "LoopCluster");
        CHECK_STR(GameNetwork::getClusterCrashText(), "Cluster: LoopCluster\n");
        CHECK(!sink.connection.empty() && sink.connection[0]);
        CHECK(GameNetwork::getConnectionServerConnection() != 0);
        ConnectionServerConnection *client = GameNetwork::getConnectionServerConnection();

        // ---- lag probe and lag reports: a connection server response gives the connection server lag and a LagReport(connection lag, game lag)
        srv->send(GameNetworkMessage("ConnectionServerLagResponse").pack(), true);
        const size_t beforeResponse = srv->received.size();
        // wait for the LagReport itself: with the 40 ms probe delay a LagRequest of the probe can arrive first (a race under load, seen in review)
        CHECK(pump(15000, [&]() {
            for (size_t i = beforeResponse; i < srv->received.size(); ++i)
                if (typeOf(srv->received[i]) == GameNetworkMessage::calculateType("LagReport"))
                    return true;
            return false;
        }));
        {
            bool haveReport = false;
            for (size_t i = beforeResponse; i < srv->received.size(); ++i)
                if (typeOf(srv->received[i]) == GameNetworkMessage::calculateType("LagReport"))
                {
                    Archive::ReadIterator ri(srv->received[i].data(), srv->received[i].size());
                    const GenericValueTypeMessage<std::pair<int32_t, int32_t> > report("LagReport", ri);
                    CHECK_EQ(report.getValue().first, client->getConnectionServerLag());
                    CHECK_EQ(report.getValue().second, 0);
                    CHECK(report.getValue().first >= 0);
                    haveReport = true;
                    break;
                }
            CHECK(haveReport);
        }
        const size_t countBeforeGame = srv->received.size();
        srv->send(GameNetworkMessage("GameServerLagResponse").pack(), true);
        size_t reportIndex = 0;
        CHECK(pump(15000, [&]() {
            for (size_t i = countBeforeGame; i < srv->received.size(); ++i)
                if (typeOf(srv->received[i]) == GameNetworkMessage::calculateType("LagReport"))
                {
                    reportIndex = i;
                    return true;
                }
            return false;
        }));
        if (reportIndex)
        {
            Archive::ReadIterator ri(srv->received[reportIndex].data(), srv->received[reportIndex].size());
            const GenericValueTypeMessage<std::pair<int32_t, int32_t> > report("LagReport", ri);
            CHECK_EQ(report.getValue().first, client->getConnectionServerLag());
            CHECK_EQ(report.getValue().second, client->getGameServerLag());
            CHECK(client->getGameServerLag() >= 0);
        }
        // the request delay is reset to the configured 40 ms after a report: the probe sends the next LagRequest once more than that has passed
        {
            const size_t before = srv->received.size();
            bool sawRequest = false;
            pump(3000, [&]() {
                for (size_t i = before; i < srv->received.size(); ++i)
                    if (typeOf(srv->received[i]) == GameNetworkMessage::calculateType("LagRequest"))
                        return sawRequest = true;
                return false;
            });
            CHECK(sawRequest);
        }
        // a LagRequest from the server with the configured delay > 0 changes nothing
        const int delayBefore = client->getLagRequestDelay();
        srv->send(GameNetworkMessage("LagRequest").pack(), true);
        pump(100, []() { return false; });
        CHECK(client->getLagRequestDelay() == delayBefore || client->getLagRequestDelay() == 40);

        // ---- server -> client messages through the emitter and the hub
        srv->send(ParametersMessage(450).pack(), true);
        CHECK(pump(15000, [&]() { return GameNetwork::getWeatherUpdateInterval() == 450; }));
        GameNetwork::setAcceptSceneCommand(true);
        NetworkVector pos;
        pos.x = 1.0f; pos.y = 2.0f; pos.z = 3.0f;
        srv->send(CmdStartScene(false, 5000, "tatooine", pos, "object/creature/player/shared_human_male.iff", 100).pack(), true);
        CHECK(pump(15000, [&]() { return scene().created == 1; }));
        CHECK_STR(scene().name.c_str(), "tatooine");

        // ---- client -> server: GameNetwork::send and setSceneChannel (reliable), byte for byte
        {
            const size_t before = srv->received.size();
            const CmdSceneReady ready;
            GameNetwork::send(ready, true);
            GameNetwork::setSceneChannel();
            CHECK(pump(15000, [&]() { return srv->received.size() >= before + 2; }));
            // the lag probe may interleave; find the two CmdSceneReady messages
            int found = 0;
            for (size_t i = before; i < srv->received.size(); ++i)
                if (srv->received[i] == packed(ready))
                    ++found;
            CHECK_EQ(found, 2);
            CHECK_EQ(GameNetwork::getLastSendSizeForTesting(), packed(ready).size());
        }

        // the unreliable send throttle with a controlled clock
        {
            ClientGameNetworkConnection::setTimeSource(&fakeTime);
            g_fakeTime = 100000;
            const uint32_t sent0 = client->getSentByteCount();
            const CmdSceneReady ready;
            const uint32_t size = static_cast<uint32_t>(packed(ready).size());
            GameNetwork::send(ready, false);                           // allowed: nothing sent for more than the interval
            CHECK_EQ(client->getSentByteCount(), sent0 + size);
            GameNetwork::send(ready, false);                           // the same frame: allowed again
            CHECK_EQ(client->getSentByteCount(), sent0 + 2 * size);
            client->endFrame();                                        // the flag is cleared (the last receive is recent: the interval stays)
            g_fakeTime = 100100;                                       // 100 ms later: inside the 150 ms interval -> dropped
            GameNetwork::send(ready, false);
            CHECK_EQ(client->getSentByteCount(), sent0 + 2 * size);
            g_fakeTime = 100200;                                       // 200 ms after the last unreliable send -> allowed
            GameNetwork::send(ready, false);
            CHECK_EQ(client->getSentByteCount(), sent0 + 3 * size);
            GameNetwork::send(ready, true);                            // reliable sends are never throttled
            CHECK_EQ(client->getSentByteCount(), sent0 + 4 * size);
            CHECK_EQ(client->getUnreliableInterval(), 150u);
            ClientGameNetworkConnection::setTimeSource(0);
        }

        // the login server connection: LoginClientId(user name, password, version)
        GameNetwork::connectLoginServer("127.0.0.1", port);
        CHECK(GameNetwork::isConnectedToLoginServer());
        CHECK(pump(15000, [&]() { return servers().size() >= 2 && !servers()[1]->received.empty(); }));
        if (servers().size() >= 2)
        {
            CHECK(servers()[1]->received[0] == packed(LoginClientId("tokenUser", "cfgPass", kNetworkVersionId)));
            CHECK(!sink.login.empty() && sink.login.back());
        }

        // the server closes the connection server connection: ConnectionServerConnectionClosed
        const size_t closedBefore = sink.connection.size();
        srv->disconnect();
        CHECK(pump(15000, [&]() { return !GameNetwork::isConnectedToConnectionServer(); }));
        CHECK(!GameNetwork::isConnectedToConnectionServer());
        CHECK(GameNetwork::getCentralServerName().empty());
        CHECK_EQ(sink.connection.size(), closedBefore + 1);
        CHECK(sink.connection.size() > closedBefore && sink.connection.back());   // the retail code passes true here too

        // orderly disconnect of the login server: GameNetwork::disconnectLoginServer
        GameNetwork::disconnectLoginServer();
        CHECK(!GameNetwork::isConnectedToLoginServer());
        pump(500, []() { return false; });

        GameNetwork::remove();
        ClientGameNetworkConnection::remove();
        delete svc;
        pump(200, []() { return false; });
        NetworkHandler::remove();
        Clock::remove();
        NetworkHandler::resetForTesting();
        ConfigSharedNetwork::installDefaults(45000);
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    PerThreadData::install();
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    FoundationDebug::setReportSink([](int, const char *) {});
    FoundationDebug::setFatalHook([](const char *text) { std::printf("FATAL: %s\n", text); });
    run();
    std::printf("game_network_loopback_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
