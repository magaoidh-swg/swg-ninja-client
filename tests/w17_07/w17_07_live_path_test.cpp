// w17_07_live_path_test.cpp -- the client's network path over real UDP on 127.0.0.1 (GameNetwork with its LoginConnection and ConnectionServerConnection against a login
// and a connection Service, compression negotiated as the live servers do: encrypt methods UserSupplied + Xor) with the routing audit and the net status counters.
//
// A path that looks at the connection's own emitter only logs one "UNIMPLEMENTED: no receiver for the game message type 0x..." line per message type the CLIENT HANDLES
// (~35 per login: the login phase, the permissions, the lag answers, CmdStartScene ...), and "bandwidth in" of the net status window stays
// blank when the library compresses inside its codec and never reaches ManagerHandler (whose totals CombatHud::NetStats reads).  Checked here:
//   * the messages a receiver consumes (the login phase messages through a global receiver, ClientPermissionsMessage, CmdStartScene through GameNetwork's listener, the lag
//     answers through ConnectionServerConnection::onReceive, the object stream names through the router's sink) produce no audit line;
//   * ChatServerStatus, which the original client has no receiver for either (and which only the object stream store parses here), is reported once as dropped like the
//     original, not as UNIMPLEMENTED;
//   * a message the original acts on and nothing here does (ChatRoomList: only parsed by the store) is the one UNIMPLEMENTED line;
//   * NetworkHandler::get{Recv,Send}Total{Compressed,Uncompressed}ByteCount advance with the traffic and CombatHud::NetStats turns them into the rates the window shows.
// Only 127.0.0.1 is contacted.
#include "TestHarness.h"
#include "PerThreadData.h"

#include "ByteStream.h"
#include "ClientGameNetworkConnection.h"
#include "ClientLoginMessages.h"
#include "ClientObjectExternals.h"
#include "Clock.h"
#include "CombatHudNetStats.h"
#include "ConfigFile.h"
#include "ConfigSharedNetwork.h"
#include "Connection.h"
#include "ConnectionServerConnection.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageAudit.h"
#include "GameMessageEnvelope.h"
#include "GameMessageRouter.h"
#include "GameNetwork.h"
#include "GameNetworkExternals.h"
#include "GameNetworkMessage.h"
#include "LoginConnection.h"
#include "LoginMessages.h"
#include "ManagerHandler.h"
#include "Message.h"
#include "NetworkHandler.h"
#include "NetworkSetupData.h"
#include "Receiver.h"
#include "Service.h"
#include "UdpConnectionMT.h"
#include "Vector.h"

#include <winsock2.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace
{
    template <int Role>
    class SrvConn : public Connection
    {
    public:
        SrvConn(UdpConnectionMT *u, TcpClient *t) : Connection(u, t), closed(0) { all().push_back(this); }
        virtual ~SrvConn()
        {
            for (size_t i = 0; i < all().size(); ++i)
                if (all()[i] == this)
                {
                    all().erase(all().begin() + static_cast<std::ptrdiff_t>(i));
                    break;
                }
        }
        virtual void onConnectionClosed() { ++closed; }
        virtual void onConnectionOpened() {}
        virtual void onReceive(const Archive::ByteStream &bs) { received.push_back(std::vector<uint8_t>(bs.getBuffer(), bs.getBuffer() + bs.getSize())); }
        using Connection::onConnectionClosed;
        using Connection::onConnectionOpened;
        static std::vector<SrvConn *> &all() { static std::vector<SrvConn *> v; return v; }
        std::vector<std::vector<uint8_t> > received;
        int closed;
    };
    typedef SrvConn<0> LoginSrv;
    typedef SrvConn<1> GameSrv;

    bool pump(int ms, const std::function<bool()> &done)
    {
        const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        while (std::chrono::steady_clock::now() < end)
        {
            Clock::update();
            GameNetwork::update();
            if (done())
                return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return false;
    }

    // a global receiver (Receiver::connectToMessage, what the client's listeners are) for the login phase and the permissions
    class LoginPhaseReader : public MessageDispatch::Receiver
    {
    public:
        LoginPhaseReader() : MessageDispatch::Receiver()
        {
            connectToMessage("LoginEnumCluster");
            connectToMessage("LoginClusterStatus");
            connectToMessage("EnumerateCharacterId");
            connectToMessage("ClientPermissionsMessage");
        }
        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message) { ++received[message.getType()]; }
        std::map<unsigned long, int> received;
    };

    // the object stream store: acts on the scene object names, only parses ChatServerStatus and ChatRoomList (as the store's regNoop entries do)
    struct StreamSink : public WorldSink
    {
        virtual void handleMessage(const uint8_t *, size_t) { ++total; }
        virtual std::vector<std::string> handledNames() const
        {
            std::vector<std::string> names;
            names.push_back("SceneCreateObjectByCrc");
            names.push_back("BaselinesMessage");
            names.push_back("ChatServerStatus");
            names.push_back("ChatRoomList");
            return names;
        }
        virtual std::vector<std::string> parseOnlyNames() const
        {
            std::vector<std::string> names;
            names.push_back("ChatServerStatus");
            names.push_back("ChatRoomList");
            return names;
        }
        int total = 0;
    };
    StreamSink *g_sink = 0;
    WorldSink *makeSink() { g_sink = new StreamSink; return g_sink; }

    bool hookLeave() { return false; }
    bool hookCreate(const std::string &, const NetworkId &, const std::string &, const Vector &, float, bool) { return true; }

    std::vector<std::string> g_lines;
    void captureLine(const char *line) { g_lines.push_back(line); }

    int linesContaining(const std::string &needle)
    {
        int n = 0;
        for (size_t i = 0; i < g_lines.size(); ++i)
            if (g_lines[i].find(needle) != std::string::npos)
                ++n;
        return n;
    }

    uint64_t consumedOf(const char *name)
    {
        const std::vector<GameMessageAudit::Tally> t = GameMessageAudit::tallies();
        for (size_t i = 0; i < t.size(); ++i)
            if (t[i].name == name)
                return t[i].consumed;
        return 0;
    }
    uint64_t receivedOf(const char *name)
    {
        const std::vector<GameMessageAudit::Tally> t = GameMessageAudit::tallies();
        for (size_t i = 0; i < t.size(); ++i)
            if (t[i].name == name)
                return t[i].received;
        return 0;
    }

    void run()
    {
        NetworkHandler::resetForTesting();
        ManagerHandler::resetTotalsForTesting();
        {
            ConfigFile c;
            c.loadString("[SharedNetwork]\nuseTcp=0\nuseNetworkThread=0\n", ".", "<test>");
            ConfigSharedNetwork::install(c, 45000);
        }
        Clock::setPlatform(0);
        Clock::install(false, false);
        NetworkHandler::install();
        CHECK_EQ(NetworkHandler::getRecvTotalCompressedByteCount(), 0);
        CHECK_EQ(NetworkHandler::getSendTotalCompressedByteCount(), 0);

        NetworkSetupData serviceSetup;
        serviceSetup.useTcp = false;
        serviceSetup.port = 0;
        serviceSetup.maxConnections = 4;
        serviceSetup.compress = true;            // the live servers negotiate encrypt method 1 (compression) + the xor pass
        Service *const loginService = new Service(ConnectionAllocator<LoginSrv>(), serviceSetup);
        Service *const gameService = new Service(ConnectionAllocator<GameSrv>(), serviceSetup);
        CHECK(loginService->getBindPort() != 0 && gameService->getBindPort() != 0);

        GameNetworkExternals::resetHooks();
        GameNetworkExternals::Hooks &hooks = GameNetworkExternals::hooks();
        hooks.config.lagRequestDelay = 600000;
        hooks.config.lagReportThreshold = 0;
        hooks.leaveGroundScene = &hookLeave;
        hooks.createGroundScene = &hookCreate;
        ClientObjectExternals::resetHooks();
        GameMessageAudit::reset();
        g_lines.clear();
        GameMessageAudit::setLogSink(&captureLine);
        ClientGameNetworkConnection::install();
        GameNetwork::install();
        GameMessageRouter::install(&makeSink);
        LoginPhaseReader reader;

        // ---- the login server: the login phase answers (token, clusters, status, characters)
        GameNetwork::setUserName("w17user");
        GameNetwork::setUserPassword("w17pass");
        GameNetwork::connectLoginServer("127.0.0.1", loginService->getBindPort());
        CHECK(pump(15000, [&]() { return !LoginSrv::all().empty() && !LoginSrv::all()[0]->received.empty(); }));
        LoginSrv *const login = LoginSrv::all().empty() ? 0 : LoginSrv::all()[0];
        CHECK(login != 0);
        if (!login)
            return;
        Archive::ByteStream token;
        const uint8_t tokenBytes[8] = {9, 8, 7, 6, 5, 4, 3, 2};
        token.put(tokenBytes, 8);
        std::vector<LoginEnumCluster::ClusterData> clusters(1);
        clusters[0].clusterId = 3;
        clusters[0].clusterName = "W17Cluster";
        clusters[0].timeZone = -5;
        std::vector<LoginClusterStatus::ClusterData> status(1);
        status[0].clusterId = 3;
        status[0].connectionServerAddress = "127.0.0.1";
        status[0].connectionServerPort = gameService->getBindPort();
        status[0].connectionServerPingPort = 0;
        status[0].populationOnline = 12;
        status[0].maxCharactersPerAccount = 2;
        status[0].status = LoginClusterStatus_ClusterData::S_up;
        std::vector<EnumerateCharacterId::Chardata> characters(1);
        characters[0].name = u"W Seventeen";
        characters[0].objectTemplateId = 0;
        characters[0].networkId = 1707;
        characters[0].clusterId = 3;
        characters[0].characterType = 1;
        login->send(LoginClientToken(token, 5150, "w17user").pack(), true);
        login->send(LoginEnumCluster(clusters, 2).pack(), true);
        login->send(LoginClusterStatus(status).pack(), true);
        login->send(EnumerateCharacterId(characters).pack(), true);
        CHECK(pump(15000, [&]() { return reader.received.size() >= 3 && GameNetwork::getLoginTokenLength() == 8; }));

        // ---- the connection server
        GameNetwork::connectConnectionServer("127.0.0.1", gameService->getBindPort(), "W17Cluster");
        CHECK(pump(15000, [&]() { return !GameSrv::all().empty() && !GameSrv::all()[0]->received.empty(); }));
        GameSrv *const game = GameSrv::all().empty() ? 0 : GameSrv::all()[0];
        CHECK(game != 0);
        if (!game)
            return;
        GameNetwork::setAcceptSceneCommand(true);
        NetworkVector position;
        position.x = 1.0f; position.y = 2.0f; position.z = 3.0f;
        game->send(ClientPermissionsMessage(true, true, false).pack(), true);
        game->send(CmdStartScene(true, 1707, "naboo", position, "object/creature/player/shared_human_male.iff", 1234).pack(), true);
        game->send(GameNetworkMessage("ConnectionServerLagResponse").pack(), true);
        game->send(GameNetworkMessage("GameServerLagResponse").pack(), true);
        game->send(GameNetworkMessage("SceneCreateObjectByCrc").pack(), true);
        game->send(GameNetworkMessage("BaselinesMessage").pack(), true);
        game->send(GameNetworkMessage("ChatServerStatus").pack(), true);
        game->send(GameNetworkMessage("ChatRoomList").pack(), true);
        game->send(GameNetworkMessage("ChatServerStatus").pack(), true);
        // 40 compressible messages: the traffic the totals should count
        for (int i = 0; i < 40; ++i)
        {
            const std::string filler(200, static_cast<char>('a' + i % 5));
            game->send(GenericValueTypeMessage<std::string>("W17Bulk", filler).pack(), true);
        }
        CHECK(pump(15000, [&]() { return receivedOf("ChatRoomList") == 1 && receivedOf("ChatServerStatus") == 2 && receivedOf("GameServerLagResponse") == 1; }));
        pump(300, []() { return false; });

        // ---- the audit: nothing the client consumes is reported
        const char *const consumed[] = {"LoginClientToken", "LoginEnumCluster", "LoginClusterStatus", "EnumerateCharacterId", "ClientPermissionsMessage", "CmdStartScene",
                                        "ConnectionServerLagResponse", "GameServerLagResponse", "SceneCreateObjectByCrc", "BaselinesMessage"};
        for (size_t i = 0; i < sizeof(consumed) / sizeof(consumed[0]); ++i)
        {
            CHECK_EQ(receivedOf(consumed[i]), static_cast<uint64_t>(1));
            CHECK_EQ(consumedOf(consumed[i]), static_cast<uint64_t>(1));
            if (consumedOf(consumed[i]) != 1)
                std::printf("  not consumed: %s\n", consumed[i]);
            CHECK_EQ(linesContaining(consumed[i]), 0);
        }
        // ChatServerStatus: the original has no receiver for it either, only the store parses it here: one line, not UNIMPLEMENTED
        CHECK_EQ(receivedOf("ChatServerStatus"), static_cast<uint64_t>(2));
        CHECK_EQ(consumedOf("ChatServerStatus"), static_cast<uint64_t>(0));
        CHECK_EQ(linesContaining("game message ChatServerStatus (0x7102b15f) dropped"), 1);
        CHECK_EQ(linesContaining("ChatServerStatus"), 1);
        // ChatRoomList: the original acts (CuiChatRoomManagerListener), here only the store parses it: the one UNIMPLEMENTED line
        CHECK_EQ(linesContaining("UNIMPLEMENTED"), 1);
        CHECK_EQ(linesContaining("UNIMPLEMENTED: no receiver for the game message ChatRoomList (0x70deb197)"), 1);
        CHECK_EQ(GameMessageAudit::unhandledMessageCount(), static_cast<uint64_t>(1));
        if (linesContaining("UNIMPLEMENTED") != 1)
            for (size_t i = 0; i < g_lines.size(); ++i)
                std::printf("  audit line: %s\n", g_lines[i].c_str());

        // ---- the byte totals of the net status window
        const int recvCompressed = NetworkHandler::getRecvTotalCompressedByteCount();
        const int recvUncompressed = NetworkHandler::getRecvTotalUncompressedByteCount();
        const int sendCompressed = NetworkHandler::getSendTotalCompressedByteCount();
        const int sendUncompressed = NetworkHandler::getSendTotalUncompressedByteCount();
        std::printf("   totals: recv %d / %d, send %d / %d (compressed / uncompressed)\n", recvCompressed, recvUncompressed, sendCompressed, sendUncompressed);
        CHECK(recvCompressed > 0 && recvUncompressed > 0 && sendCompressed > 0 && sendUncompressed > 0);
        // 40 messages of 200 repeated bytes plus the others: the server's sends (counted as send totals as well, the process holds both ends) compress well
        CHECK(recvUncompressed > recvCompressed);
        CHECK(ManagerHandler::getTotalCompressionRatio() > 1.0);

        // CombatHud::NetStats (Game::runGameLoopOnce, every frame) turns the totals into the per second rates SwgCuiNetStatus prints ("%1.1f/%1.1f" in kilobytes)
        CombatHud::NetStats::reset();
        CombatHud::NetStats::update(1.25f);
        CHECK(CombatHud::NetStats::getRecvBytesPerSecond() > 0);
        CHECK(CombatHud::NetStats::getSendBytesPerSecond() > 0);
        CHECK_EQ(CombatHud::NetStats::getRecvBytesPerSecond(), static_cast<int>(static_cast<float>(recvCompressed) / 1.25f));
        CHECK_EQ(CombatHud::NetStats::getSendBytesPerSecond(), static_cast<int>(static_cast<float>(sendCompressed) / 1.25f));
        CHECK_EQ(CombatHud::NetStats::getRecvUncompressedBytesPerSecond(), static_cast<int>(static_cast<float>(recvUncompressed) / 1.25f));

        // ---- shut down
        game->disconnect();
        CHECK(pump(15000, [&]() { return !GameNetwork::isConnectedToConnectionServer(); }));
        GameNetwork::disconnectLoginServer();
        pump(300, []() { return false; });

        GameMessageAudit::setLogSink(0);
        GameMessageAudit::reset();
        CombatHud::NetStats::reset();
        GameMessageRouter::remove();
        GameNetwork::remove();
        ClientGameNetworkConnection::remove();
        delete loginService;
        delete gameService;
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
    std::printf("w17_07_live_path_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
