// network_login_test.cpp -- unit tests for the login / character-select messages and the LoginFlow state machine, with
// SYNTHETIC data only (no sockets leaving the machine: the UdpManager runs with sendDisabled on loopback).
//   (1) pack/unpack round trip of every login-phase message, wire sizes/layout, truncation, trailing data
//   (2) LoginFlow driven by injected application packets: state order, sent messages, failure paths, config keys
#include "ClientLoginMessages.h"
#include "ConfigFile.h"
#include "GameNetworkMessage.h"
#include "LoginFlow.h"
#include "LoginMessages.h"
#include "UdpManager.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

namespace
{
    int g_failures = 0;
    int g_checks = 0;
#define CHECK(cond)                                                                    \
    do                                                                                 \
    {                                                                                  \
        ++g_checks;                                                                    \
        if (!(cond))                                                                   \
        {                                                                              \
            ++g_failures;                                                              \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                \
        }                                                                              \
    } while (0)

    uint32_t rd32(const uint8_t *p) { uint32_t v; std::memcpy(&v, p, 4); return v; }
    uint16_t rd16(const uint8_t *p) { uint16_t v; std::memcpy(&v, p, 2); return v; }

    // ---------------------------------------------------------------------------------------------- messages
    void testMessages()
    {
        // LoginClientId: count 4, three strings, 6 + 2+4 + 2+9 + 2+14 = 39 bytes (the size the original client sends)
        {
            LoginClientId m("abcd", "123456789", "20050408-18:00");
            Archive::ByteStream b = m.pack();
            CHECK(b.getSize() == 39);
            CHECK(rd16(b.getBuffer()) == 4);
            CHECK(rd32(b.getBuffer() + 2) == GameNetworkMessage::calculateType("LoginClientId"));
            CHECK(rd32(b.getBuffer() + 2) == 0x41131F96u); // Core3 AccountVersionMessage constant
            Archive::ReadIterator ri = b.begin();
            LoginClientId back(ri);
            CHECK(back.getId() == "abcd" && back.getKey() == "123456789" && back.getVersion() == kNetworkVersionId);
        }
        // LoginClientToken
        {
            const uint8_t raw[68] = {1, 2, 3, 4, 5};
            LoginClientToken m(Archive::ByteStream(raw, sizeof(raw)), 0xA1B2C3D4u, "abcd");
            Archive::ByteStream b = m.pack();
            CHECK(b.getSize() == 6 + 4 + 68 + 4 + 2 + 4); // 88, as a server sends it
            Archive::ReadIterator ri = b.begin();
            LoginClientToken back(ri);
            CHECK(back.getToken().getSize() == 68 && std::memcmp(back.getToken().getBuffer(), raw, 5) == 0);
            CHECK(back.getStationId() == 0xA1B2C3D4u && back.getUsername() == "abcd");
        }
        // LoginEnumCluster
        {
            std::vector<LoginEnumCluster::ClusterData> v(2);
            v[0].clusterId = 2; v[0].clusterName = "Alpha Cluster"; v[0].timeZone = -28800;
            v[1].clusterId = 4; v[1].clusterName = "Beta Cluster 1"; v[1].timeZone = 3600;
            LoginEnumCluster m(v, 8);
            Archive::ByteStream b = m.pack();
            CHECK(b.getSize() == 6 + 4 + (4 + 2 + 13 + 4) + (4 + 2 + 14 + 4) + 4);
            CHECK(rd32(b.getBuffer() + 2) == 0xC11C63B9u);
            Archive::ReadIterator ri = b.begin();
            LoginEnumCluster back(ri);
            CHECK(back.getData().size() == 2 && back.getData()[1].clusterName == "Beta Cluster 1" && back.getData()[0].timeZone == -28800);
            CHECK(back.getMaxCharactersPerAccount() == 8);
            // truncated input throws
            Archive::ReadIterator cut(b.getBuffer(), b.getSize() - 6);
            bool threw = false;
            try { LoginEnumCluster t(cut); } catch (const Archive::ReadException &) { threw = true; }
            CHECK(threw);
            // an absurd element count is rejected, not allocated
            Archive::ByteStream evil;
            const uint16_t cnt = 3; const uint32_t type = GameNetworkMessage::calculateType("LoginEnumCluster"), huge = 0xFFFFFFF0u;
            evil.put(&cnt, 2); evil.put(&type, 4); evil.put(&huge, 4);
            Archive::ReadIterator er = evil.begin();
            threw = false;
            try { LoginEnumCluster t(er); } catch (const Archive::ReadException &) { threw = true; }
            CHECK(threw);
        }
        // LoginClusterStatus: element = 4 + (2+n) + 2 + 2 + 5*4 + 1
        {
            std::vector<LoginClusterStatus::ClusterData> v(2);
            v[0].clusterId = 2; v[0].connectionServerAddress = "10.1.2.3"; v[0].connectionServerPort = 44463; v[0].connectionServerPingPort = 44462;
            v[0].populationOnline = 100; v[0].populationOnlineStatus = 3250; v[0].maxCharactersPerAccount = 8; v[0].timeZone = -28800; v[0].status = LoginClusterStatus_ClusterData::S_up;
            v[1] = v[0]; v[1].clusterId = 4; v[1].connectionServerAddress = "192.168.100.200"; v[1].connectionServerPort = 44483; v[1].dontRecommend = true;
            LoginClusterStatus m(v);
            Archive::ByteStream b = m.pack();
            CHECK(b.getSize() == 6 + 4 + (4 + 2 + 8 + 4 + 20 + 1) + (4 + 2 + 15 + 4 + 20 + 1));
            Archive::ReadIterator ri = b.begin();
            LoginClusterStatus back(ri);
            CHECK(back.getData().size() == 2 && back.getData()[1].connectionServerAddress == "192.168.100.200" && back.getData()[1].dontRecommend);
            CHECK(back.getData()[0].connectionServerPort == 44463 && back.getData()[0].connectionServerPingPort == 44462 && back.getData()[0].status == 2);
            CHECK(back.getData()[0].populationOnline == 100 && back.getData()[0].populationOnlineStatus == 3250 && back.getData()[0].timeZone == -28800);
        }
        // EnumerateCharacterId: element = 4 + 2n + 4 + 8 + 4 + 4
        {
            std::vector<EnumerateCharacterId::Chardata> v(2);
            v[0].name = u"Tester One"; v[0].objectTemplateId = 0x22727757u; v[0].networkId = 0x0102030405060708LL; v[0].clusterId = 2; v[0].characterType = 1;
            v[1].name = u"Zed"; v[1].objectTemplateId = 0x060E51D5u; v[1].networkId = -5; v[1].clusterId = 4; v[1].characterType = 2;
            EnumerateCharacterId m(v);
            Archive::ByteStream b = m.pack();
            CHECK(b.getSize() == 6 + 4 + (4 + 20 + 20) + (4 + 6 + 20));
            Archive::ReadIterator ri = b.begin();
            EnumerateCharacterId back(ri);
            CHECK(back.getData().size() == 2 && back.getData()[0].name == u"Tester One" && back.getData()[0].networkId == 0x0102030405060708LL);
            CHECK(back.getData()[1].networkId == -5 && back.getData()[1].characterType == 2 && back.getData()[1].objectTemplateId == 0x060E51D5u);
            // empty list
            EnumerateCharacterId none((std::vector<EnumerateCharacterId::Chardata>()));
            CHECK(none.pack().getSize() == 10);
        }
        // ClientIdMsg / SelectCharacter / ErrorMessage / CmdSceneReady
        {
            const uint8_t tok[68] = {9};
            ClientIdMsg m(0, Archive::ByteStream(tok, sizeof(tok)), kNetworkVersionId);
            CHECK(m.pack().getSize() == 98); // as the original client sends it
            SelectCharacter s(0x1122334455667788LL);
            CHECK(s.pack().getSize() == 14);
            ErrorMessage e("name", "text", true);
            Archive::ByteStream b = e.pack();
            CHECK(b.getSize() == 6 + 2 + 4 + 2 + 4 + 1);
            Archive::ReadIterator ri = b.begin();
            ErrorMessage back(ri);
            CHECK(back.getErrorName() == "name" && back.getDescription() == "text" && back.getFatal());
            CHECK(CmdSceneReady().pack().getSize() == 6);
            CHECK(rd16(CmdSceneReady().pack().getBuffer()) == 1);
        }
        // ClientPermissionsMessage: 3 bools (Core3's 4th byte is ignored)
        {
            ClientPermissionsMessage m(true, true, false);
            Archive::ByteStream b = m.pack();
            CHECK(b.getSize() == 9);
            uint8_t four[10];
            std::memcpy(four, b.getBuffer(), 9);
            four[9] = 0;
            four[0] = 4;
            Archive::ReadIterator ri(four, 10);
            ClientPermissionsMessage back(ri);
            CHECK(back.getCanLogin() && back.getCanCreateRegularCharacter() && !back.getCanCreateJediCharacter());
        }
        // CmdStartScene: 6 + 1 + 8 + (2+n) + 12 + (2+m) + 8
        {
            NetworkVector pos;
            pos.x = 3417.5f; pos.y = 5.0f; pos.z = -5008.5f;
            CmdStartScene m(false, 0x1122334455667788LL, "terrain/tatooine.trn", pos, "object/creature/player/shared_zabrak_male.iff", 23255);
            Archive::ByteStream b = m.pack();
            CHECK(b.getSize() == 6 + 1 + 8 + (2 + 20) + 12 + (2 + 45) + 8);
            CHECK(rd32(b.getBuffer() + 2) == 0x3AE6DFAEu); // Core3 constant
            Archive::ReadIterator ri = b.begin();
            CmdStartScene back(ri);
            CHECK(!back.getDisableWorldSnapshot() && back.getObjectId() == 0x1122334455667788LL && back.getSceneName() == "terrain/tatooine.trn");
            CHECK(back.getStartPosition().x == 3417.5f && back.getStartPosition().z == -5008.5f && back.getTimeSeconds() == 23255);
            CHECK(back.getTemplateName() == "object/creature/player/shared_zabrak_male.iff");
        }
        // small one-value messages and lag probes
        {
            ParametersMessage p(900);
            CHECK(p.pack().getSize() == 10 && rd32(p.pack().getBuffer() + 2) == 0x487652DAu);
            Archive::ByteStream pb = p.pack();
            Archive::ReadIterator pr = pb.begin();
            CHECK(ParametersMessage(pr).getValue() == 900);
            ServerTimeMessage st(23255);
            CHECK(st.pack().getSize() == 14 && rd32(st.pack().getBuffer() + 2) == 0x2EBC3BD9u);
            GenericValueTypeMessage<std::pair<int32_t, int32_t>> lag("LagReport", std::make_pair(136, 7));
            Archive::ByteStream lb = lag.pack();
            CHECK(lb.getSize() == 14 && rd16(lb.getBuffer()) == 2);
            Archive::ReadIterator lr = lb.begin();
            GenericValueTypeMessage<std::pair<int32_t, int32_t>> lagBack("LagReport", lr);
            CHECK(lagBack.getValue().first == 136 && lagBack.getValue().second == 7);
            CHECK(GenericValueTypeMessage<bool>("ChatServerStatus", true).pack().getSize() == 7);
            CHECK(GenericValueTypeMessage<bool>("ClientInactivityMessage", false).pack().getSize() == 7);
            CHECK(GenericValueTypeMessage<uint32_t>("ConnectPlayerMessage", 0).pack().getSize() == 10);
            CHECK(GenericValueTypeMessage<int32_t>("ConnectPlayerResponseMessage", 0).pack().getSize() == 10);
            CHECK(GameNetworkMessage("LagRequest").pack().getSize() == 6);
            CHECK(rd32(GameNetworkMessage("CmdSceneReady").pack().getBuffer() + 2) == 0x43FD1C22u);
        }
    }

    // ---------------------------------------------------------------------------------------------- flow
    struct Sent
    {
        std::string name;
        std::vector<uint8_t> bytes;
    };

    void inject(UdpConnection *con, const GameNetworkMessage &m)
    {
        Archive::ByteStream b = m.pack();
        con->GetHandler()->OnRoutePacket(con, b.getBuffer(), (int)b.getSize());
    }

    UdpConnectionConfig plainConfig()
    {
        UdpConnectionConfig c;
        c.encryptCode = 0x11223344;
        c.crcBytes = 2;
        c.encryptMethod[0] = cEncryptMethodUserSupplied;
        c.encryptMethod[1] = cEncryptMethodXor;
        c.maxRawPacketSize = 496;
        return c;
    }

    UdpManagerParams offlineParams()
    {
        UdpManagerParams p;
        p.sendDisabled = true;
        p.bindLoopbackOnly = true;
        p.keepAliveDelay = 0;
        p.noDataTimeout = 0;
        p.clockSyncDelay = 0;
        return p;
    }

    LoginFlowConfig baseConfig()
    {
        LoginFlowConfig c;
        c.loginServerAddress = "127.0.0.1";
        c.loginServerPort = 9;
        c.loginId = "abcd";
        c.loginPassword = "123456789";
        c.connectionServerAddressOverride = "127.0.0.1";
        c.connectionServerPortOverride = 10;
        c.stageTimeoutMs = 0;
        return c;
    }

    void feedLoginPhase(LoginFlow &flow, uint32_t downCluster)
    {
        UdpConnection *lc = flow.loginUdpConnection();
        const uint8_t tok[68] = {7, 7, 7};
        inject(lc, LoginClientToken(Archive::ByteStream(tok, sizeof(tok)), 77, "abcd"));
        std::vector<LoginEnumCluster::ClusterData> cl(2);
        cl[0].clusterId = 2; cl[0].clusterName = "Alpha";
        cl[1].clusterId = 4; cl[1].clusterName = "Beta";
        inject(lc, LoginEnumCluster(cl, 8));
        std::vector<LoginClusterStatus::ClusterData> st(2);
        st[0].clusterId = 2; st[0].connectionServerAddress = "10.0.0.2"; st[0].connectionServerPort = 1111; st[0].status = LoginClusterStatus_ClusterData::S_up;
        st[1].clusterId = 4; st[1].connectionServerAddress = "10.0.0.4"; st[1].connectionServerPort = 2222; st[1].status = LoginClusterStatus_ClusterData::S_up;
        for (auto &s : st)
            if (s.clusterId == downCluster)
                s.status = LoginClusterStatus_ClusterData::S_down;
        inject(lc, LoginClusterStatus(st));
        std::vector<EnumerateCharacterId::Chardata> av(3);
        av[0].name = u"One"; av[0].networkId = 1001; av[0].clusterId = 2; av[0].characterType = 1;
        av[1].name = u"Two"; av[1].networkId = 1002; av[1].clusterId = 4; av[1].characterType = 1;
        av[2].name = u"Three"; av[2].networkId = 1003; av[2].clusterId = 4; av[2].characterType = 1;
        inject(lc, EnumerateCharacterId(av));
    }

    void testFlowHappyPath()
    {
        UdpManager mgr(offlineParams());
        CHECK(mgr.IsValid());
        LoginFlowConfig cfg = baseConfig();
        cfg.selectName = "TWO"; // case-insensitive
        std::vector<Sent> sent;
        std::vector<LoginFlow::State> seen;
        {
            LoginFlow flow(cfg, mgr);
            flow.onSend = [&](const GameNetworkMessage &m, const Archive::ByteStream &b, bool) { sent.push_back({m.getCmdName(), b.data()}); };
            flow.onStateChanged = [&](LoginFlow::State s) { seen.push_back(s); };
            CHECK(flow.start() && flow.state() == LoginFlow::LoginConnecting);
            flow.loginUdpConnection()->ForceConnected(plainConfig());
            flow.notifyConnectComplete(flow.loginUdpConnection());
            CHECK(flow.state() == LoginFlow::LoginIdSent && sent.size() == 1 && sent[0].name == "LoginClientId");
            {
                Archive::ReadIterator ri(sent[0].bytes.data(), sent[0].bytes.size());
                LoginClientId id(ri);
                CHECK(id.getId() == "abcd" && id.getKey() == "123456789" && id.getVersion() == "20050408-18:00");
            }
            feedLoginPhase(flow, 0);
            CHECK(flow.clusters().size() == 2 && flow.avatars().size() == 3 && flow.maxCharactersPerAccount() == 8);
            CHECK(flow.state() == LoginFlow::CharacterListReceived);
            flow.update(); // deferred connect
            CHECK(flow.state() == LoginFlow::ConnectionServerConnecting && flow.connectionServerUdpConnection());
            flow.connectionServerUdpConnection()->ForceConnected(plainConfig());
            flow.notifyConnectComplete(flow.connectionServerUdpConnection());
            CHECK(flow.state() == LoginFlow::ClientIdSent && sent.size() == 3 && sent[1].name == "ClientIdMsg" && sent[2].name == "LagRequest");
            {
                Archive::ReadIterator ri(sent[1].bytes.data(), sent[1].bytes.size());
                ClientIdMsg cid(ri);
                CHECK(cid.getToken().getSize() == 68 && cid.getToken().getBuffer()[0] == 7 && cid.getGameBitsToClear() == 0 && cid.getVersion() == kNetworkVersionId);
            }
            UdpConnection *cc = flow.connectionServerUdpConnection();
            inject(cc, ClientPermissionsMessage(true, true, false));
            inject(cc, GameNetworkMessage("ConnectionServerLagResponse"));
            inject(cc, GameNetworkMessage("GameServerLagResponse"));
            CHECK(flow.state() == LoginFlow::PermissionsReceived);
            CHECK(sent.size() == 5); // SelectCharacter is deferred to the next update()
            flow.update();
            CHECK(sent.size() == 6 && sent[3].name == "LagReport" && sent[4].name == "LagReport" && sent[5].name == "SelectCharacter");
            {
                Archive::ReadIterator ri(sent[5].bytes.data(), sent[5].bytes.size());
                CHECK(SelectCharacter(ri).getId() == 1002); // "Two"
            }
            CHECK(flow.state() == LoginFlow::CharacterSelected);
            NetworkVector pos;
            inject(cc, GenericValueTypeMessage<bool>("ChatServerStatus", true));
            inject(cc, CmdStartScene(false, 1002, "terrain/tatooine.trn", pos, "object/creature/player/shared_human_male.iff", 5));
            CHECK(flow.state() == LoginFlow::SceneStarted && flow.hasStartScene() && flow.startSceneName() == "terrain/tatooine.trn");
            flow.update();
            CHECK(flow.loginUdpConnection()->GetStatus() == UdpConnection::cStatusDisconnected); // login session released
            CHECK(flow.state() == LoginFlow::SceneStarted);
            CHECK(flow.sceneLoaded() && flow.state() == LoginFlow::SceneReadySent && sent.back().name == "CmdSceneReady" && sent.back().bytes.size() == 6);
            CHECK(!flow.sceneLoaded());
            flow.shutdown();
            CHECK(flow.state() == LoginFlow::Disconnected);
        }
        const LoginFlow::State expect[] = {LoginFlow::LoginConnecting, LoginFlow::LoginIdSent, LoginFlow::TokenReceived,
                                           LoginFlow::ClusterListReceived, LoginFlow::ClusterStatusReceived, LoginFlow::CharacterListReceived,
                                           LoginFlow::ConnectionServerConnecting, LoginFlow::ClientIdSent, LoginFlow::PermissionsReceived,
                                           LoginFlow::CharacterSelected, LoginFlow::SceneStarted, LoginFlow::SceneReadySent, LoginFlow::Disconnected};
        CHECK(seen.size() == sizeof(expect) / sizeof(expect[0]));
        for (size_t i = 0; i < seen.size() && i < sizeof(expect) / sizeof(expect[0]); ++i)
            CHECK(seen[i] == expect[i]);
    }

    void testFlowStopsAtCharacterList()
    {
        UdpManager mgr(offlineParams());
        LoginFlow flow(baseConfig(), mgr); // no selection configured: --login-test without --select
        flow.start();
        flow.loginUdpConnection()->ForceConnected(plainConfig());
        flow.notifyConnectComplete(flow.loginUdpConnection());
        feedLoginPhase(flow, 0);
        flow.update();
        CHECK(flow.state() == LoginFlow::CharacterListReceived && !flow.connectionServerUdpConnection());
        CHECK(!flow.selectAvatar(3)); // out of range
        flow.shutdown();
        CHECK(flow.state() == LoginFlow::Disconnected && flow.loginUdpConnection()->GetStatus() == UdpConnection::cStatusDisconnected);
    }

    void testFlowFailures()
    {
        {   // cluster of the selected avatar is down
            UdpManager mgr(offlineParams());
            LoginFlowConfig cfg = baseConfig();
            cfg.selectIndex = 1;
            LoginFlow flow(cfg, mgr);
            flow.start();
            flow.loginUdpConnection()->ForceConnected(plainConfig());
            flow.notifyConnectComplete(flow.loginUdpConnection());
            feedLoginPhase(flow, 4);
            flow.update();
            CHECK(flow.state() == LoginFlow::Failed && flow.failureReason().find("down") != std::string::npos);
        }
        {   // server ErrorMessage on the login session; the failure text never contains the password
            UdpManager mgr(offlineParams());
            LoginFlow flow(baseConfig(), mgr);
            flow.start();
            flow.loginUdpConnection()->ForceConnected(plainConfig());
            flow.notifyConnectComplete(flow.loginUdpConnection());
            inject(flow.loginUdpConnection(), ErrorMessage("LoginFailed", "bad credentials for abcd 123456789", true));
            CHECK(flow.state() == LoginFlow::Failed);
            CHECK(flow.failureReason().find("123456789") == std::string::npos && flow.failureReason().find("abcd") == std::string::npos);
        }
        {   // canLogin = false
            UdpManager mgr(offlineParams());
            LoginFlowConfig cfg = baseConfig();
            cfg.selectIndex = 0;
            LoginFlow flow(cfg, mgr);
            flow.start();
            flow.loginUdpConnection()->ForceConnected(plainConfig());
            flow.notifyConnectComplete(flow.loginUdpConnection());
            feedLoginPhase(flow, 0);
            flow.update();
            flow.connectionServerUdpConnection()->ForceConnected(plainConfig());
            flow.notifyConnectComplete(flow.connectionServerUdpConnection());
            inject(flow.connectionServerUdpConnection(), ClientPermissionsMessage(false, false, false));
            CHECK(flow.state() == LoginFlow::Failed);
        }
        {   // login session dropped before the character list arrived
            UdpManager mgr(offlineParams());
            LoginFlow flow(baseConfig(), mgr);
            flow.start();
            flow.loginUdpConnection()->ForceConnected(plainConfig());
            flow.notifyConnectComplete(flow.loginUdpConnection());
            flow.loginUdpConnection()->InternalDisconnect(cDisconnectReasonOtherSideTerminated);
            CHECK(flow.state() == LoginFlow::Failed);
        }
        {   // stage timeout
            UdpManager mgr(offlineParams());
            LoginFlowConfig cfg = baseConfig();
            cfg.stageTimeoutMs = 30;
            LoginFlow flow(cfg, mgr);
            flow.start();
            flow.loginUdpConnection()->ForceConnected(plainConfig());
            flow.notifyConnectComplete(flow.loginUdpConnection());
            std::this_thread::sleep_for(std::chrono::milliseconds(80));
            flow.update();
            CHECK(flow.state() == LoginFlow::Failed && flow.failureReason().find("timeout") != std::string::npos);
        }
        {   // a hostname without a resolver is refused (offline tests never resolve names)
            UdpManager mgr(offlineParams());
            LoginFlowConfig cfg = baseConfig();
            cfg.loginServerAddress = "login.example.invalid";
            LoginFlow flow(cfg, mgr);
            CHECK(!flow.start() && flow.state() == LoginFlow::Failed);
        }
    }

    void testConfigKeys()
    {
        ConfigFile c;
        c.loadString("[ClientGame]\nloginServerAddress0=login.example.invalid\nloginServerPort0=44453\n"
                     "loginClientID=user1\nloginClientPassword=pw\nautoConnectToLoginServer=true\ngameBitsToClear=3\n"
                     "launcherAvatarName=Foo\n[SharedNetworkMessages]\nversion=X\n",
                     ".");
        LoginFlowConfig cfg = LoginFlowConfig::fromConfig(c);
        CHECK(cfg.loginServerAddress == "login.example.invalid" && cfg.loginServerPort == 44453);
        CHECK(cfg.loginId == "user1" && cfg.loginPassword == "pw" && cfg.autoConnectToLoginServer);
        CHECK(cfg.gameBitsToClear == 3 && cfg.selectName == "Foo" && cfg.networkVersion == "X");
        ConfigFile empty;
        LoginFlowConfig d = LoginFlowConfig::fromConfig(empty);
        CHECK(d.loginServerAddress == "localhost" && d.loginServerPort == 44453 && d.loginId.empty() && !d.autoConnectToLoginServer);
        CHECK(d.networkVersion == "20050408-18:00" && d.gameBitsToClear == 0);
        ConfigFile plain;
        plain.loadString("[ClientGame]\nloginServerAddress=10.9.8.7\nloginServerPort=1234\n", ".");
        LoginFlowConfig p = LoginFlowConfig::fromConfig(plain);
        CHECK(p.loginServerAddress == "10.9.8.7" && p.loginServerPort == 1234);
    }
}

int main()
{
    testMessages();
    testFlowHappyPath();
    testFlowStopsAtCharacterList();
    testFlowFailures();
    testConfigKeys();
    std::printf("network_login_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
