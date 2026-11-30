// w9_01_transport_test.cpp -- the client transport end to end over real UDP on 127.0.0.1: GameNetwork with its LoginConnection and ConnectionServerConnection (and the
// TaskConnection) against three Services (the sharedNetwork server role) that play the login server, the connection server and the task server, with
// GameMessageRouter connected to MessageDispatch.  This is the path the CUI login and the world entry take (CuiLoginNetwork forwards to GameNetwork).
//
// Checked: LoginClientId and ClientIdMsg on the wire; the login phase messages (LoginClientToken, LoginEnumCluster, LoginClusterStatus, EnumerateCharacterId) reach a
// receiver that reads a Message<ByteStream> payload (what CuiLoginManager's Listener does) with the exact packed bytes; the token the login server issued is the
// one ClientIdMsg carries; CmdStartScene reaches the scene start hook with the sent values; the object stream names are delivered to the router's sink, the others are not;
// GameNetwork::send / setSceneChannel reach the connection server byte for byte; the task command reaches the task server through TaskConnection.
// Only 127.0.0.1 is contacted.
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
#include "GameMessageRouter.h"
#include "GameNetwork.h"
#include "GameNetworkExternals.h"
#include "GameNetworkMessage.h"
#include "LoginConnection.h"
#include "LoginMessages.h"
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
    // one server connection class per role, so that each Service has its own list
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
    typedef SrvConn<2> TaskSrv;

    std::vector<uint8_t> bytesOf(const Archive::ByteStream &b) { return std::vector<uint8_t>(b.getBuffer(), b.getBuffer() + b.getSize()); }
    std::vector<uint8_t> packed(const GameNetworkMessage &m) { return bytesOf(m.pack()); }

    bool contains(const std::vector<std::vector<uint8_t> > &list, const std::vector<uint8_t> &m)
    {
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i] == m)
                return true;
        return false;
    }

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

    // a receiver that reads Message<ByteStream> payloads like the CUI login manager's Listener
    class LoginPhaseReader : public MessageDispatch::Receiver
    {
    public:
        LoginPhaseReader() : MessageDispatch::Receiver()
        {
            connectToMessage("LoginEnumCluster");
            connectToMessage("LoginClusterStatus");
            connectToMessage("EnumerateCharacterId");
            connectToMessage("ClientPermissionsMessage");
            connectToMessage("LoginConnectionOpened");
            connectToMessage("ConnectionServerConnectionOpened");
        }
        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
            const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
            if (message.isType("LoginConnectionOpened"))
                ++loginOpened;
            else if (message.isType("ConnectionServerConnectionOpened"))
                ++connectionOpened;
            if (payload)
                payloads[message.getType()] = std::vector<uint8_t>(payload->getValue().getBuffer(), payload->getValue().getBuffer() + payload->getValue().getSize());
        }
        int loginOpened = 0, connectionOpened = 0;
        std::map<unsigned long, std::vector<uint8_t> > payloads;
    };

    // the sink of the router: records the names of the messages by their types
    struct StreamSink : public WorldSink
    {
        virtual void handleMessage(const uint8_t *data, size_t size)
        {
            uint16_t count = 0;
            uint32_t type = 0;
            if (GameNetworkMessage::peekHeader(data, size, count, type))
                ++types[type];
            ++total;
        }
        virtual std::vector<std::string> handledNames() const
        {
            std::vector<std::string> names;
            names.push_back("SceneCreateObjectByCrc");
            names.push_back("BaselinesMessage");
            names.push_back("SceneEndBaselines");
            return names;
        }
        std::map<uint32_t, int> types;
        int total = 0;
    };
    StreamSink *g_sink = 0;
    WorldSink *makeSink() { g_sink = new StreamSink; return g_sink; }

    struct SceneRecord
    {
        int created = 0, left = 0;
        std::string name, templateName;
        NetworkId id;
        float x = 0, y = 0, z = 0, time = 0;
        bool disable = false;
    };
    SceneRecord &scene() { static SceneRecord s; return s; }
    bool hookLeave() { ++scene().left; return false; }
    bool hookCreate(const std::string &name, const NetworkId &id, const std::string &templateName, const Vector &position, float time, bool disable)
    {
        SceneRecord &s = scene();
        ++s.created;
        s.name = name; s.id = id; s.templateName = templateName; s.x = position.x; s.y = position.y; s.z = position.z; s.time = time; s.disable = disable;
        return true;
    }

    void run()
    {
        NetworkHandler::resetForTesting();
        {
            ConfigFile c;
            c.loadString("[SharedNetwork]\nuseTcp=0\nuseNetworkThread=0\n", ".", "<test>");
            ConfigSharedNetwork::install(c, 45000);
        }
        Clock::setPlatform(0);
        Clock::install(false, false);
        NetworkHandler::install();

        NetworkSetupData serviceSetup;
        serviceSetup.useTcp = false;
        serviceSetup.port = 0;
        serviceSetup.maxConnections = 4;
        Service *const loginService = new Service(ConnectionAllocator<LoginSrv>(), serviceSetup);
        Service *const gameService = new Service(ConnectionAllocator<GameSrv>(), serviceSetup);
        Service *const taskService = new Service(ConnectionAllocator<TaskSrv>(), serviceSetup);
        CHECK(loginService->getBindPort() != 0 && gameService->getBindPort() != 0 && taskService->getBindPort() != 0);

        GameNetworkExternals::resetHooks();
        GameNetworkExternals::Hooks &hooks = GameNetworkExternals::hooks();
        hooks.config.lagRequestDelay = 600000;
        hooks.config.lagReportThreshold = 0;
        hooks.config.taskConnectionAddress = "127.0.0.1";
        hooks.config.taskConnectionPort = taskService->getBindPort();   // GameNetwork opens a TaskConnection when both keys are set
        hooks.leaveGroundScene = &hookLeave;
        hooks.createGroundScene = &hookCreate;
        ClientObjectExternals::resetHooks();
        ClientGameNetworkConnection::install();
        GameNetwork::install();
        GameMessageRouter::install(&makeSink);
        LoginPhaseReader reader;

        // ---- the task connection: the command goes to the task server, reliably, as the packed message
        {
            const GameNetworkMessage command("TaskCommandTest");
            GameNetwork::sendTaskCommand(command);
            CHECK(pump(15000, [&]() { return !TaskSrv::all().empty() && !TaskSrv::all()[0]->received.empty(); }));
            if (!TaskSrv::all().empty() && !TaskSrv::all()[0]->received.empty())
                CHECK(TaskSrv::all()[0]->received[0] == packed(command));
        }

        // ---- the login server: LoginClientId(user, password, version) when the connection opens
        GameNetwork::setUserName("w9user");
        GameNetwork::setUserPassword("w9pass");
        GameNetwork::connectLoginServer("127.0.0.1", loginService->getBindPort());
        CHECK(GameNetwork::isConnectedToLoginServer());
        CHECK(pump(15000, [&]() { return !LoginSrv::all().empty() && !LoginSrv::all()[0]->received.empty(); }));
        LoginSrv *const login = LoginSrv::all().empty() ? 0 : LoginSrv::all()[0];
        CHECK(login != 0);
        if (!login)
            return;
        CHECK(login->received[0] == packed(LoginClientId("w9user", "w9pass", kNetworkVersionId)));
        CHECK(pump(2000, [&]() { return reader.loginOpened == 1; }));

        // the login phase answers: token, cluster list, cluster status, character list
        Archive::ByteStream token;
        const uint8_t tokenBytes[8] = {9, 8, 7, 6, 5, 4, 3, 2};
        token.put(tokenBytes, 8);
        const LoginClientToken tokenMessage(token, 5150, "w9user");
        std::vector<LoginEnumCluster::ClusterData> clusters(1);
        clusters[0].clusterId = 3;
        clusters[0].clusterName = "W9Cluster";
        clusters[0].timeZone = -5;
        const LoginEnumCluster enumCluster(clusters, 2);
        std::vector<LoginClusterStatus::ClusterData> status(1);
        status[0].clusterId = 3;
        status[0].connectionServerAddress = "127.0.0.1";
        status[0].connectionServerPort = gameService->getBindPort();
        status[0].connectionServerPingPort = 0;
        status[0].populationOnline = 12;
        status[0].maxCharactersPerAccount = 2;
        status[0].status = LoginClusterStatus_ClusterData::S_up;
        const LoginClusterStatus clusterStatus(status);
        std::vector<EnumerateCharacterId::Chardata> characters(1);
        characters[0].name = u"W Nine";
        characters[0].objectTemplateId = 0;
        characters[0].networkId = 909;
        characters[0].clusterId = 3;
        characters[0].characterType = 1;
        const EnumerateCharacterId characterList(characters);
        login->send(tokenMessage.pack(), true);
        login->send(enumCluster.pack(), true);
        login->send(clusterStatus.pack(), true);
        login->send(characterList.pack(), true);
        CHECK(pump(15000, [&]() { return reader.payloads.size() >= 3 && GameNetwork::getLoginTokenLength() == 8; }));
        CHECK(reader.payloads[GameNetworkMessage::calculateType("LoginEnumCluster")] == packed(enumCluster));
        CHECK(reader.payloads[GameNetworkMessage::calculateType("LoginClusterStatus")] == packed(clusterStatus));
        CHECK(reader.payloads[GameNetworkMessage::calculateType("EnumerateCharacterId")] == packed(characterList));
        CHECK_EQ(GameNetwork::getStationId(), 5150);
        CHECK_STR(GameNetwork::getUserName().c_str(), "w9user");
        CHECK(GameNetwork::getLoginToken() != 0 && std::memcmp(GameNetwork::getLoginToken(), tokenBytes, 8) == 0);
        // the payload the reader parsed is a valid message
        {
            const std::vector<uint8_t> &bytes = reader.payloads[GameNetworkMessage::calculateType("LoginEnumCluster")];
            Archive::ReadIterator ri(bytes.data(), bytes.size());
            const LoginEnumCluster parsed(ri);
            CHECK_EQ(parsed.getData().size(), static_cast<size_t>(1));
            CHECK(!parsed.getData().empty() && parsed.getData()[0].clusterName == "W9Cluster");
        }

        // ---- the connection server: ClientIdMsg(bits, the token the login server issued, version) first
        GameNetwork::connectConnectionServer("127.0.0.1", gameService->getBindPort(), "W9Cluster");
        CHECK(GameNetwork::isConnectedToConnectionServer());
        CHECK(pump(15000, [&]() { return !GameSrv::all().empty() && !GameSrv::all()[0]->received.empty(); }));
        GameSrv *const game = GameSrv::all().empty() ? 0 : GameSrv::all()[0];
        CHECK(game != 0);
        if (!game)
            return;
        {
            const ClientIdMsg expected(0, token, kNetworkVersionId);
            CHECK(contains(game->received, packed(expected)));
        }
        CHECK(pump(2000, [&]() { return reader.connectionOpened == 1; }));
        CHECK_STR(GameNetwork::getCentralServerName().c_str(), "W9Cluster");

        // ---- ClientPermissionsMessage reaches the login-phase reader; CmdStartScene reaches the scene start hook with the values sent
        const ClientPermissionsMessage permissions(true, true, false);
        game->send(permissions.pack(), true);
        CHECK(pump(15000, [&]() { return reader.payloads.count(GameNetworkMessage::calculateType("ClientPermissionsMessage")) != 0; }));
        CHECK(reader.payloads[GameNetworkMessage::calculateType("ClientPermissionsMessage")] == packed(permissions));

        GameNetwork::setAcceptSceneCommand(true);                                         // the avatar page sets it when the user presses Next
        NetworkVector position;
        position.x = 10.5f; position.y = 20.25f; position.z = -30.0f;
        game->send(CmdStartScene(true, 909, "naboo", position, "object/creature/player/shared_human_male.iff", 123456).pack(), true);
        CHECK(pump(15000, [&]() { return scene().created == 1; }));
        CHECK_STR(scene().name.c_str(), "naboo");
        CHECK_STR(scene().templateName.c_str(), "object/creature/player/shared_human_male.iff");
        CHECK_EQ(scene().id.getValue(), static_cast<int64_t>(909));
        CHECK(scene().x == 10.5f && scene().y == 20.25f && scene().z == -30.0f);
        CHECK(scene().time == 123456.0f);
        CHECK(scene().disable);
        CHECK_EQ(scene().left, 1);                                                        // hooks().leaveGroundScene runs first
        // ConnectionServerConnectionOpened started the sink of this session; nothing of the object stream arrived yet
        CHECK(g_sink != 0);

        // ---- the object stream: connected names are delivered, the others are not
        if (g_sink)
        {
            const int before = g_sink->total;
            game->send(GameNetworkMessage("SceneCreateObjectByCrc").pack(), true);
            game->send(GameNetworkMessage("BaselinesMessage").pack(), true);
            game->send(GameNetworkMessage("SceneEndBaselines").pack(), true);
            game->send(GameNetworkMessage("SomeMessageNobodyConnected").pack(), true);
            game->send(GameNetworkMessage("SceneEndBaselines").pack(), true);
            CHECK(pump(15000, [&]() { return g_sink->total >= before + 4; }));
            pump(300, []() { return false; });
            CHECK_EQ(g_sink->total, before + 4);
            CHECK_EQ(g_sink->types[GameNetworkMessage::calculateType("SceneEndBaselines")], 2);
            CHECK_EQ(g_sink->types[GameNetworkMessage::calculateType("BaselinesMessage")], 1);
        }

        // ---- client -> server through GameNetwork::send / setSceneChannel
        {
            const CmdSceneReady ready;
            const size_t before = game->received.size();
            GameNetwork::setSceneChannel();
            GameNetwork::send(GameNetworkMessage("W9Probe"), true);
            CHECK(pump(15000, [&]() { return game->received.size() >= before + 2; }));
            CHECK(contains(game->received, packed(ready)));
            CHECK(contains(game->received, packed(GameNetworkMessage("W9Probe"))));
        }

        // ---- the server closes: ConnectionServerConnectionClosed
        game->disconnect();
        CHECK(pump(15000, [&]() { return !GameNetwork::isConnectedToConnectionServer(); }));
        GameNetwork::disconnectLoginServer();
        pump(300, []() { return false; });

        GameMessageRouter::remove();
        GameNetwork::remove();
        ClientGameNetworkConnection::remove();
        delete loginService;
        delete gameService;
        delete taskService;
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
    std::printf("w9_01_transport_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
