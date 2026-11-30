// game_network_unit_test.cpp -- behaviour tests of the GameNetwork hub (message listener, state, scene start, controller routing, status lines, sync stamp helpers).
// Expectations derive from the behaviour of the original client, never from the implementation under test.
// The connection layer (sockets) is the loopback test's business; here the messages the connections emit are emitted by hand through a MessageDispatch::Emitter,
// exactly like ClientGameNetworkConnection::onReceive / the status handlers do.
#include "TestHarness.h"

#include "ClientController.h"
#include "ClientLoginMessages.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "GameNetwork.h"
#include "GameNetworkExternals.h"
#include "LoginMessages.h"
#include "Message.h"
#include "NetworkIdManager.h"
#include "ObjControllerMessages.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Transceiver.h"
#include "Vector.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace
{
    // ---- captured reports / fatals
    std::vector<std::string> &reports() { static std::vector<std::string> v; return v; }
    std::vector<std::string> &fatals() { static std::vector<std::string> v; return v; }
    void captureReport(int, const char *text) { reports().push_back(text); }
    void captureFatal(const char *text) { fatals().push_back(text); }
    bool reportContains(const std::string &needle)
    {
        for (size_t i = 0; i < reports().size(); ++i)
            if (reports()[i].find(needle) != std::string::npos)
                return true;
        return false;
    }

    // ---- the Transceiver messages of the hub
    struct StateSink
    {
        std::vector<bool> login, connection;
        void onLogin(const bool &v) { login.push_back(v); }
        void onConnection(const bool &v) { connection.push_back(v); }
    };

    MessageDispatch::Emitter &emitter() { static MessageDispatch::Emitter e; return e; }
    void emitStatus(const char *name)
    {
        MessageDispatch::MessageBase message(name);
        emitter().emitMessage(message);
    }
    void emitGame(const GameNetworkMessage &m)
    {
        GameMessageEnvelope envelope(m);
        emitter().emitMessage(envelope);
    }

    // ---- hook recorders
    struct HookLog
    {
        std::vector<std::string> crashAdded, crashRemoved, crashStatic;
        int clearedResource, clearedAttributes;
        int leaveCalls, createCalls;
        bool leaveResult, createResult;
        std::string sceneName, templateName;
        NetworkId sceneCharacter;
        float sceneX, sceneY, sceneZ, sceneTime;
        bool sceneDisable;
        int controllerDataCalls;
        HookLog() { reset(); }
        void reset()
        {
            crashAdded.clear(); crashRemoved.clear(); crashStatic.clear();
            clearedResource = clearedAttributes = 0;
            leaveCalls = createCalls = 0;
            leaveResult = false;
            createResult = true;
            sceneName.clear(); templateName.clear();
            sceneCharacter = NetworkId(0);
            sceneX = sceneY = sceneZ = sceneTime = 0.0f;
            sceneDisable = false;
            controllerDataCalls = 0;
        }
    };
    HookLog &hl() { static HookLog h; return h; }

    int fakeStationId() { return 1234567; }
    void hookAddCrash(const char *b) { hl().crashAdded.push_back(b); }
    void hookRemoveCrash(const char *b) { hl().crashRemoved.push_back(b); }
    void hookStaticCrash(const char *t) { hl().crashStatic.push_back(t); }
    void hookClearResource() { ++hl().clearedResource; }
    void hookClearAttributes() { ++hl().clearedAttributes; }
    bool hookLeave() { ++hl().leaveCalls; return hl().leaveResult; }
    bool hookCreate(const std::string &scene, const NetworkId &id, const std::string &tmpl, const Vector &pos, float time, bool disable)
    {
        ++hl().createCalls;
        hl().sceneName = scene;
        hl().sceneCharacter = id;
        hl().templateName = tmpl;
        hl().sceneX = pos.x; hl().sceneY = pos.y; hl().sceneZ = pos.z;
        hl().sceneTime = time;
        hl().sceneDisable = disable;
        return hl().createResult;
    }
    MessageQueue::Data *hookControllerData(const ObjControllerMessage &)
    {
        ++hl().controllerDataCalls;
        return new MessageQueue::Data;
    }

    void configure(bool anonymous, bool contact)
    {
        GameNetworkExternals::resetHooks();
        GameNetworkExternals::Hooks &h = GameNetworkExternals::hooks();
        h.config.loginClientId = "cfgUser";
        h.config.loginClientPassword = "cfgPass";
        h.config.anonymousCrashReports = anonymous;
        h.config.allowCustomerContact = contact;
        h.getConfiguredStationId = &fakeStationId;
        h.addCrashDynamicText = &hookAddCrash;
        h.removeCrashDynamicText = &hookRemoveCrash;
        h.addCrashStaticText = &hookStaticCrash;
        h.clearResourceTypes = &hookClearResource;
        h.clearObjectAttributes = &hookClearAttributes;
        h.leaveGroundScene = &hookLeave;
        h.createGroundScene = &hookCreate;
        h.makeControllerData = &hookControllerData;
        hl().reset();
        reports().clear();
        fatals().clear();
    }

    // ------------------------------------------------------------------------------------------------------------------------------
    void testConstruction()
    {
        std::printf("-- construction and destruction\n");
        configure(true, false);
        GameNetwork::install();
        CHECK(GameNetwork::isInstalled());
        CHECK_STR(GameNetwork::getUserName().c_str(), "cfgUser");
        CHECK_STR(GameNetwork::getUserPassword().c_str(), "cfgPass");
        CHECK_EQ(GameNetwork::getStationId(), 1234567);
        CHECK_EQ(GameNetwork::getLoginTokenLength(), static_cast<uint16_t>(0));
        CHECK(GameNetwork::getLoginToken() == 0);
        CHECK(GameNetwork::getCentralServerName().empty());
        CHECK(!GameNetwork::isConnectedToLoginServer());
        CHECK(!GameNetwork::isConnectedToConnectionServer());
        CHECK(GameNetwork::getConnectionServerConnection() == 0);
        CHECK_EQ(GameNetwork::getWeatherUpdateInterval(), 0);
        CHECK(!GameNetwork::getAcceptSceneCommandForTesting());
        CHECK_STR(GameNetwork::getClusterCrashText(), "Cluster: unknown\n");
        CHECK_STR(GameNetwork::getUserCrashText(), "User: 1234567 unknown\n");
        // anonymous crash reports: only the cluster line is registered; allowCustomerContact false -> "0"
        CHECK_EQ(hl().crashAdded.size(), static_cast<size_t>(1));
        CHECK(!hl().crashAdded.empty() && hl().crashAdded[0] == "Cluster: unknown\n");
        CHECK_EQ(hl().crashStatic.size(), static_cast<size_t>(1));
        CHECK(!hl().crashStatic.empty() && hl().crashStatic[0] == "Contact: 0\n");
        GameNetwork::remove();
        CHECK(!GameNetwork::isInstalled());
        CHECK_EQ(hl().crashRemoved.size(), static_cast<size_t>(1));   // only the cluster line again

        // not anonymous, customer contact allowed: both lines
        configure(false, true);
        GameNetwork::install();
        CHECK_EQ(hl().crashAdded.size(), static_cast<size_t>(2));
        CHECK(hl().crashAdded.size() == 2 && hl().crashAdded[1] == "User: 1234567 unknown\n");
        CHECK(!hl().crashStatic.empty() && hl().crashStatic[0] == "Contact: 1\n");
        GameNetwork::remove();
        CHECK_EQ(hl().crashRemoved.size(), static_cast<size_t>(2));
    }

    void testListenerState()
    {
        std::printf("-- the listener: connection state messages\n");
        configure(true, false);
        GameNetwork::install();
        MessageDispatch::Callback cb;
        StateSink sink;
        cb.connect(sink, &StateSink::onLogin, static_cast<GameNetwork::Messages::LoginServerConnectionChanged *>(0));
        cb.connect(sink, &StateSink::onConnection, static_cast<GameNetwork::Messages::ConnectionServerConnectionChanged *>(0));

        emitStatus("LoginConnectionOpened");
        CHECK_EQ(sink.login.size(), static_cast<size_t>(1));
        CHECK(!sink.login.empty() && sink.login[0]);
        emitStatus("LoginConnectionClosed");
        CHECK_EQ(sink.login.size(), static_cast<size_t>(2));
        CHECK(sink.login.size() == 2 && !sink.login[1]);   // the login server closed notification passes false

        // the connection server opened: the pending cluster name becomes the central server name, the status line is rewritten, the caches are cleared
        GameNetwork::setPendingCentralServerNameForTesting("Test Cluster");
        emitStatus("ConnectionServerConnectionOpened");
        CHECK_STR(GameNetwork::getCentralServerName().c_str(), "Test Cluster");
        CHECK(GameNetwork::getPendingCentralServerNameForTesting().empty());
        CHECK_STR(GameNetwork::getClusterCrashText(), "Cluster: Test Cluster\n");
        CHECK_EQ(hl().clearedResource, 1);
        CHECK_EQ(hl().clearedAttributes, 1);
        CHECK_EQ(sink.connection.size(), static_cast<size_t>(1));
        CHECK(!sink.connection.empty() && sink.connection[0]);
        // closed: the central name is emptied, the transceiver runs with TRUE again (the original stores the constant 1)
        emitStatus("ConnectionServerConnectionClosed");
        CHECK(GameNetwork::getCentralServerName().empty());
        CHECK_EQ(sink.connection.size(), static_cast<size_t>(2));
        CHECK(sink.connection.size() == 2 && sink.connection[1]);
        // GameConnectionClosed is listened to but ignored
        emitStatus("GameConnectionClosed");
        CHECK_EQ(sink.connection.size(), static_cast<size_t>(2));
        CHECK_EQ(sink.login.size(), static_cast<size_t>(2));

        // a very long name is cut at 127 characters + NUL by the 128 byte status buffer (an implementation choice: the original leaves the _vsnprintf result of
        // 128 characters unterminated; the behaviour is identical below 128 characters)
        GameNetwork::setPendingCentralServerNameForTesting(std::string(300, 'c'));
        emitStatus("ConnectionServerConnectionOpened");
        CHECK_EQ(std::strlen(GameNetwork::getClusterCrashText()), static_cast<size_t>(127));
        GameNetwork::remove();
    }

    void testLoginToken()
    {
        std::printf("-- LoginClientToken\n");
        configure(true, false);
        GameNetwork::install();
        {
            Archive::ByteStream token;
            const uint8_t bytes[5] = {1, 2, 3, 250, 255};
            token.put(bytes, 5);
            emitGame(LoginClientToken(token, 4242, "tokenUser"));
        }
        CHECK_EQ(GameNetwork::getLoginTokenLength(), static_cast<uint16_t>(5));
        CHECK(GameNetwork::getLoginToken() != 0);
        if (GameNetwork::getLoginToken())
            CHECK(std::memcmp(GameNetwork::getLoginToken(), "\x01\x02\x03\xfa\xff", 5) == 0);
        CHECK_EQ(GameNetwork::getStationId(), 4242);
        CHECK_STR(GameNetwork::getUserName().c_str(), "tokenUser");
        CHECK_STR(GameNetwork::getUserCrashText(), "User: 4242 tokenUser\n");

        // the length is the byte sized difference of the token pointers = the token size modulo 256
        {
            Archive::ByteStream token;
            std::vector<uint8_t> big(300);
            for (size_t i = 0; i < big.size(); ++i)
                big[i] = static_cast<uint8_t>(i * 7 + 3);
            token.put(big.data(), big.size());
            emitGame(LoginClientToken(token, 99, "bigToken"));
            CHECK_EQ(GameNetwork::getLoginTokenLength(), static_cast<uint16_t>(300 % 256));
            CHECK(GameNetwork::getLoginToken() != 0 && std::memcmp(GameNetwork::getLoginToken(), big.data(), 300 % 256) == 0);
        }
        {
            Archive::ByteStream token;
            std::vector<uint8_t> exact(256, 0x5a);
            token.put(exact.data(), exact.size());
            emitGame(LoginClientToken(token, 100, "u"));
            CHECK_EQ(GameNetwork::getLoginTokenLength(), static_cast<uint16_t>(0));
        }
        // the user name and password setters
        GameNetwork::setUserName("renamed");
        GameNetwork::setUserPassword("secret2");
        CHECK_STR(GameNetwork::getUserName().c_str(), "renamed");
        CHECK_STR(GameNetwork::getUserPassword().c_str(), "secret2");
        GameNetwork::remove();
    }

    void testParametersAndErrors()
    {
        std::printf("-- ParametersMessage and ErrorMessage\n");
        configure(true, false);
        FoundationDebug::setFatalHook(&captureFatal);
        FoundationDebug::setReportSink(&captureReport);
        GameNetwork::install();
        emitGame(ParametersMessage(900));
        CHECK_EQ(GameNetwork::getWeatherUpdateInterval(), 900);
        emitGame(ParametersMessage(-5));
        CHECK_EQ(GameNetwork::getWeatherUpdateInterval(), -5);

        emitGame(ErrorMessage("SomeError", "just a note", false));
        CHECK(fatals().empty());
        emitGame(ErrorMessage("BadThing", "the server says no", true));
        CHECK_EQ(fatals().size(), static_cast<size_t>(1));
        CHECK(!fatals().empty() && fatals()[0].find("Server Forced Fatal: BadThing : the server says no") != std::string::npos);
        GameNetwork::remove();
    }

    void testStartScene()
    {
        std::printf("-- CmdStartScene and startScene\n");
        configure(true, false);
        FoundationDebug::setFatalHook(&captureFatal);
        FoundationDebug::setReportSink(&captureReport);
        GameNetwork::install();
        NetworkVector pos;
        pos.x = 10.5f; pos.y = -3.0f; pos.z = 99.25f;
        const CmdStartScene start(true, 0x123456789abLL, "naboo", pos, "object/creature/player/shared_human_male.iff", 1234567890123LL);

        // the scene command is not accepted by default: discarded with a warning
        emitGame(start);
        CHECK_EQ(hl().createCalls, 0);
        CHECK(reportContains("Discarding CmdStartScene message because we don't want to enter a scene right now."));

        GameNetwork::setAcceptSceneCommand(true);
        reports().clear();
        emitGame(start);
        CHECK_EQ(hl().leaveCalls, 1);
        CHECK_EQ(hl().createCalls, 1);
        CHECK_STR(hl().sceneName.c_str(), "naboo");
        CHECK_STR(hl().templateName.c_str(), "object/creature/player/shared_human_male.iff");
        CHECK(hl().sceneCharacter == NetworkId(0x123456789abLL));
        CHECK(hl().sceneX == 10.5f && hl().sceneY == -3.0f && hl().sceneZ == 99.25f);
        CHECK(hl().sceneTime == static_cast<float>(1234567890123LL));   // fild qword -> fstp dword
        CHECK(hl().sceneDisable);
        CHECK(!reportContains("Discarding"));
        CHECK(!reportContains("Could not load scene"));

        // a ground scene that was left re-enables scene commands, a scene that cannot be created is a warning
        GameNetwork::setAcceptSceneCommand(false);
        // (the false case above already discarded; now accept again and let the leave succeed)
        GameNetwork::setAcceptSceneCommand(true);
        hl().leaveResult = true;
        hl().createResult = false;
        emitGame(start);
        CHECK(reportContains("Could not load scene naboo"));
        CHECK(GameNetwork::getAcceptSceneCommandForTesting());
        GameNetwork::remove();
    }

    // ------------------------------------------------------------------------------------------------------------------------------
    Controller *createController(Object &owner) { return new ClientController(&owner); }

    void testObjController()
    {
        std::printf("-- ObjControllerMessage routing\n");
        configure(true, false);
        FoundationDebug::setReportSink(&captureReport);
        ClientObjectExternals::resetHooks();
        ClientObjectExternals::hooks().createClientController = &createController;
        GameNetwork::install();

        ClientObjectTemplate *tmpl = new ClientObjectTemplate("object/test/shared_unit.iff");
        ClientObject *object = new ClientObject(tmpl);
        object->setNetworkId(NetworkId(31337));
        NetworkIdManager::addObject(*object);

        NetTransform t;
        // an unknown object: nothing happens, the payload is never made
        {
            std::unique_ptr<ObjControllerMessage> m = makeDataTransformMessage(777, 5, 1, t, 1.5f, 0x23);
            emitGame(*m);
            CHECK_EQ(hl().controllerDataCalls, 0);
        }
        CHECK(object->getController() == 0);
        // a known object without a controller gets the default controller and the message is queued with flags & ~1 | 4
        {
            std::unique_ptr<ObjControllerMessage> m = makeDataTransformMessage(31337, 0x3f800000u, 1, t, 1.5f, 0x23);
            emitGame(*m);
        }
        CHECK(object->getController() != 0);
        CHECK(dynamic_cast<ClientController *>(object->getController()) != 0);
        CHECK_EQ(hl().controllerDataCalls, 1);
        if (Controller *c = object->getController())
        {
            CHECK_EQ(c->getMessageQueue()->getNumberOfPendingMessages(), 1);
            // messages become readable after beginFrame
            c->getMessageQueue()->beginFrame();
            CHECK_EQ(c->getNumberOfMessages(), 1);
            int message = 0;
            float value = 0.0f;
            uint32_t flags = 0;
            MessageQueue::Data *data = 0;
            c->getMessage(0, &message, &value, &data, &flags);
            CHECK_EQ(message, 0x71);                       // DataTransform
            CHECK_EQ(flags, (0x23u & ~1u) | 4u);           // 0x462fd?: flags & 0xfffffffe | 4
            CHECK(data != 0);
            uint32_t bits;
            std::memcpy(&bits, &value, 4);
            CHECK_EQ(bits, 0x3f800000u);                    // the message value is the sync stamp (float bits)
        }
        // a second message uses the existing controller
        {
            std::unique_ptr<ObjControllerMessage> m = makeDataTransformMessage(31337, 0x40000000u, 2, t, 1.5f, 0x21);
            emitGame(*m);
        }
        CHECK_EQ(hl().controllerDataCalls, 2);
        NetworkIdManager::removeObject(*object);
        delete object;
        delete tmpl;
        GameNetwork::remove();
        ClientObjectExternals::resetHooks();
    }

    void testSyncStamps()
    {
        std::printf("-- sync stamp helpers\n");
        configure(true, false);
        GameNetwork::install();
        // the unsigned 16 bit difference b - a; above 0x7fff it is 0xffff - difference
        CHECK_EQ(GameNetwork::syncStampShortDeltaTime(0, 0), 0u);
        CHECK_EQ(GameNetwork::syncStampShortDeltaTime(10, 15), 5u);
        CHECK_EQ(GameNetwork::syncStampShortDeltaTime(15, 10), 0xffffu - 0xfffbu);   // 10 - 15 = 0xfffb
        CHECK_EQ(GameNetwork::syncStampShortDeltaTime(0, 0x7fff), 0x7fffu);
        CHECK_EQ(GameNetwork::syncStampShortDeltaTime(0, static_cast<short>(0x8000)), 0xffffu - 0x8000u);
        CHECK_EQ(GameNetwork::syncStampShortDeltaTime(static_cast<short>(0xfff0), 5), 21u);   // wraps around
        // the same with 32 bits and 0xffffffff - difference
        CHECK_EQ(GameNetwork::syncStampLongDeltaTime(100, 250), 150u);
        CHECK_EQ(GameNetwork::syncStampLongDeltaTime(250, 100), 0xffffffffu - static_cast<uint32_t>(-150));
        CHECK_EQ(GameNetwork::syncStampLongDeltaTime(0, 0x7fffffff), 0x7fffffffu);
        CHECK_EQ(GameNetwork::syncStampLongDeltaTime(0, static_cast<int>(0x80000000u)), 0xffffffffu - 0x80000000u);
        // without a connection server: the stamp is 0
        CHECK_EQ(GameNetwork::getServerSyncStampLong(), 0u);
        CHECK(GameNetwork::computeDeltaTimeInSeconds(2000) == 2000 * 0.001f);
        CHECK(GameNetwork::computeDeltaTimeInSeconds(0) == 0.0f);
        GameNetwork::remove();
    }

    void testSendWithoutConnection()
    {
        std::printf("-- send without a connection server connection\n");
        configure(true, false);
        FoundationDebug::setReportSink(&captureReport);
        ClientObjectExternals::resetHooks();
        GameNetwork::install();
        const CmdSceneReady ready;
        GameNetwork::send(ready, true);
        CHECK(reportContains("GameNetwork::send attempt to send message [CmdSceneReady] with no connection server connection."));
        // single player: no warning
        reports().clear();
        ClientObjectExternals::hooks().getSinglePlayer = []() { return true; };
        GameNetwork::send(ready, true);
        CHECK(!reportContains("GameNetwork::send"));
        // the login server send is silent without a login connection
        GameNetwork::sendToLoginServer(ready, true);
        CHECK(reports().empty());
        GameNetwork::setSceneChannel();   // nothing without a connection server
        CHECK(reports().empty());
        ClientObjectExternals::resetHooks();
        GameNetwork::remove();
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    PerThreadData::install();
    testConstruction();
    testListenerState();
    testLoginToken();
    testParametersAndErrors();
    testStartScene();
    testObjController();
    testSyncStamps();
    testSendWithoutConnection();
    std::printf("game_network_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
