// w17_07_audit_test.cpp -- GameMessageAudit, the classification behind the "no receiver" diagnostic of ClientGameNetworkConnection::onReceive.
//
// 1. The generated tables: the crc of every row is the Crc of its name; the 35 message types of a login to a Core3 server (without a name each would be an
//    "UNIMPLEMENTED: no receiver for the game message type 0x..." line of ClientGameNetworkConnection.cpp) all have a name, among them ChatServerStatus (0x7102b15f),
//    ChatOnGetFriendsList (0xe97ab594) and ChatOnGetIgnoreList (0xf8c275b0); the original's receiver table (OriginalMessageReceivers.inc) names the function that connects
//    each message the client acts on and has no row for those three and for the lag answers (ConnectionServerConnection::onReceive consumes the latter).
// 2. classify(): a receiver on the emitter, a receiver connected through the MessageManager (what nearly every receiver of the client is, Receiver::connectToMessage),
//    a static callback and the connection itself all consume; the same receiver on both counts once; the router's listener consumes only what the sink acts on
//    (parse-and-count entries do not) and the scene object messages only while a scene exists.  A message nobody consumes is judged against the original: unhandled when
//    the original connects a receiver that acts, dropped like the original otherwise.
// 3. noteReceived(): the first message of a type per verdict is logged (UNIMPLEMENTED only for the unhandled ones), the tallies count every message.
#include "TestHarness.h"
#include "PerThreadData.h"

#include "ByteStream.h"
#include "Emitter.h"
#include "GameMessageAudit.h"
#include "GameMessageEnvelope.h"
#include "GameMessageRouter.h"
#include "GameNetworkMessage.h"
#include "Message.h"
#include "MessageManager.h"
#include "Receiver.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace
{
    using GameMessageAudit::Verdict;

    uint32_t typeOf(const char *name) { return GameNetworkMessage::calculateType(name); }

    class CountingReceiver : public MessageDispatch::Receiver
    {
    public:
        CountingReceiver() : MessageDispatch::Receiver(), count(0) {}
        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &) { ++count; }
        int count;
    };

    std::vector<std::string> g_lines;
    void captureLine(const char *line) { g_lines.push_back(line); }

    int countContaining(const std::string &needle)
    {
        int n = 0;
        for (size_t i = 0; i < g_lines.size(); ++i)
            if (g_lines[i].find(needle) != std::string::npos)
                ++n;
        return n;
    }

    // ---- 1. the tables ------------------------------------------------------------------------------------------------------------------------------
    void testTables()
    {
        std::printf("-- the generated tables\n");
        const size_t rows = GameMessageAudit::originalRowCount();
        CHECK(rows >= 140);
        std::set<uint32_t> crcs;
        int badCrc = 0;
        for (size_t i = 0; i < rows; ++i)
        {
            const GameMessageAudit::OriginalRow &row = GameMessageAudit::originalRows()[i];
            if (row.crc != typeOf(row.name))
            {
                ++badCrc;
                std::printf("FAIL %s: crc 0x%08x is not the Crc of the name (0x%08x)\n", row.name, row.crc, typeOf(row.name));
            }
            CHECK(row.address >= 0x401000u && row.address < 0x1400000u);
            CHECK(row.connectingFunctions >= 1);
            CHECK(crcs.insert(row.crc).second);
        }
        CHECK_EQ(badCrc, 0);
        CHECK(GameMessageAudit::knownNameCount() >= 200);

        // the 35 message types of a login to a Core3 server and the names they resolve to
        struct Live
        {
            uint32_t crc;
            const char *name;
        };
        const Live live[] = {
            {0x08485e17, "ChatPersistentMessageToClient"}, {0x08a1c126, "UpdatePvpStatusMessage"}, {0x12862153, "DeltasMessage"}, {0x1590f63c, "ConnectionServerLagResponse"},
            {0x1b24f808, "UpdateTransformMessage"}, {0x2c436037, "SceneEndBaselines"}, {0x2ebc3bd9, "ServerTimeMessage"}, {0x3436aeb6, "LoginClusterStatus"},
            {0x3ae6dfae, "CmdStartScene"}, {0x43fd1c22, "CmdSceneReady"}, {0x486356ea, "ServerWeatherMessage"}, {0x487652da, "ParametersMessage"},
            {0x4d45d504, "SceneDestroyObject"}, {0x56cbde9e, "UpdateContainmentMessage"}, {0x61148fd4, "RequestCategoriesResponseMessage"},
            {0x6137556f, "ConnectPlayerResponseMessage"}, {0x65ea4574, "EnumerateCharacterId"}, {0x68a75f0c, "BaselinesMessage"}, {0x6d2a6413, "ChatSystemMessage"},
            {0x6ea42d80, "NewTicketActivityResponseMessage"}, {0x70deb197, "ChatRoomList"}, {0x7102b15f, "ChatServerStatus"}, {0x789a4e0a, "GameServerLagResponse"},
            {0x80ce5e46, "ObjControllerMessage"}, {0xaab296c6, "LoginClientToken"}, {0xc11c63b9, "LoginEnumCluster"}, {0xc867ab5a, "UpdateTransformWithParentMessage"},
            {0xe00730e5, "ClientPermissionsMessage"}, {0xe69bdc0a, "ChatOnEnteredRoom"}, {0xe8ec5877, "ChatOnDestroyRoom"}, {0xe97ab594, "ChatOnGetFriendsList"},
            {0xf3f12f2a, "AttributeListMessage"}, {0xf612499c, "UpdateCellPermissionMessage"}, {0xf8c275b0, "ChatOnGetIgnoreList"}, {0xfe89ddea, "SceneCreateObjectByCrc"}};
        for (size_t i = 0; i < sizeof(live) / sizeof(live[0]); ++i)
        {
            CHECK_STR(GameMessageAudit::nameOf(live[i].crc), live[i].name);
            CHECK_EQ(typeOf(live[i].name), live[i].crc);
        }

        // the original's receivers: the function that connects the name
        struct Origin
        {
            const char *name;
            uint32_t address;
        };
        const Origin origin[] = {{"LoginEnumCluster", 0x898490},    {"LoginClusterStatus", 0x898490}, {"EnumerateCharacterId", 0x898490}, {"ClientPermissionsMessage", 0x898490},
                                 {"ChatSystemMessage", 0x8abd20},   {"ChatPersistentMessageToClient", 0x8efd90}, {"ChatRoomList", 0xa6e840}, {"ChatOnDestroyRoom", 0xa6e840},
                                 {"ConnectPlayerResponseMessage", 0xa19480}, {"BaselinesMessage", 0x518eb0}, {"ServerTimeMessage", 0x518eb0}, {"LaunchBrowserMessage", 0x518eb0},
                                 {"ObjControllerMessage", 0x461670}, {"AttributeListMessage", 0x4f9c40}, {"CommoditiesItemTypeListResponse", 0x6a7f10}};
        for (size_t i = 0; i < sizeof(origin) / sizeof(origin[0]); ++i)
            CHECK_EQ(GameMessageAudit::originalReceiverAddress(typeOf(origin[i].name)), origin[i].address);
        // no receiver in the original: the three Core3 chat messages (no string for them in the executable) and the lag answers (the connection consumes them)
        CHECK_EQ(GameMessageAudit::originalReceiverAddress(typeOf("ChatServerStatus")), 0u);
        CHECK_EQ(GameMessageAudit::originalReceiverAddress(typeOf("ChatOnGetFriendsList")), 0u);
        CHECK_EQ(GameMessageAudit::originalReceiverAddress(typeOf("ChatOnGetIgnoreList")), 0u);
        CHECK_EQ(GameMessageAudit::originalReceiverAddress(typeOf("ConnectionServerLagResponse")), 0u);
        CHECK_EQ(GameMessageAudit::originalReceiverAddress(typeOf("GameServerLagResponse")), 0u);
        // connected by the scene receiver but acting on nothing
        CHECK(GameMessageAudit::originalIgnores(typeOf("AiDebugString")));
        CHECK(GameMessageAudit::originalIgnores(typeOf("SaveTextOnClient")));
        CHECK(GameMessageAudit::originalIgnores(typeOf("UpdatePostureMessage")));
        CHECK(!GameMessageAudit::originalIgnores(typeOf("LaunchBrowserMessage")));
        CHECK(GameMessageAudit::originalReceiverAddress(typeOf("AiDebugString")) != 0);
    }

    // ---- 2. classify --------------------------------------------------------------------------------------------------------------------------------
    void testClassify()
    {
        std::printf("-- classify: emitter, MessageManager, static callback, connection\n");
        MessageDispatch::Emitter emitter;

        // nobody, and the original has no receiver either
        Verdict v = GameMessageAudit::classify(emitter, typeOf("ChatServerStatus"));
        CHECK(v.disposition == GameMessageAudit::DispositionIgnoredLikeOriginal);
        CHECK_STR(v.name, "ChatServerStatus");
        CHECK_EQ(v.originalAddress, 0u);
        CHECK(GameMessageAudit::describe(v).find("connects no receiver for it either") != std::string::npos);
        CHECK(GameMessageAudit::describe(v).find("UNIMPLEMENTED") == std::string::npos);

        // nobody, and the original acts: a gap, the only verdict logged as UNIMPLEMENTED
        v = GameMessageAudit::classify(emitter, typeOf("LoginEnumCluster"));
        CHECK(v.disposition == GameMessageAudit::DispositionUnhandled);
        CHECK_EQ(v.originalAddress, 0x898490u);
        const std::string gap = GameMessageAudit::describe(v);
        CHECK(gap.find("UNIMPLEMENTED: no receiver for the game message LoginEnumCluster (0xc11c63b9)") == 0);
        CHECK(gap.find("0x00898490") != std::string::npos);

        // the original connects the name but its receiver does nothing (skips AiDebugString and SaveTextOnClient)
        v = GameMessageAudit::classify(emitter, typeOf("AiDebugString"));
        CHECK(v.disposition == GameMessageAudit::DispositionIgnoredLikeOriginal && v.originalIgnores && v.originalAddress == 0x518eb0u);
        CHECK(GameMessageAudit::describe(v).find("does nothing for it") != std::string::npos);

        // a name nothing here knows
        const uint32_t unknown = typeOf("W1707NobodyKnowsThisMessage");
        v = GameMessageAudit::classify(emitter, unknown);
        CHECK(v.disposition == GameMessageAudit::DispositionIgnoredLikeOriginal && v.name[0] == 0);
        CHECK(GameMessageAudit::describe(v).find("name not known") != std::string::npos);

        // a receiver connected through the MessageManager (Receiver::connectToMessage): what the client's listeners are
        {
            CountingReceiver manager;
            manager.connectToMessage("LoginEnumCluster");
            v = GameMessageAudit::classify(emitter, typeOf("LoginEnumCluster"));
            CHECK(v.disposition == GameMessageAudit::DispositionConsumed && v.managerReceivers == 1 && v.emitterReceivers == 0 && v.staticCallbacks == 0);
            CHECK(GameMessageAudit::describe(v).find("consumed by") != std::string::npos);
        }
        // the receiver is gone with its destructor
        v = GameMessageAudit::classify(emitter, typeOf("LoginEnumCluster"));
        CHECK(v.disposition == GameMessageAudit::DispositionUnhandled);

        // a receiver on the emitter itself
        {
            CountingReceiver own;
            own.connectToEmitter(emitter, "LoginClusterStatus");
            v = GameMessageAudit::classify(emitter, typeOf("LoginClusterStatus"));
            CHECK(v.disposition == GameMessageAudit::DispositionConsumed && v.emitterReceivers == 1 && v.managerReceivers == 0);
            // the same receiver connected both ways is called once (MessageManager::emitMessage skips the receivers the emitter has) and counted once
            own.connectToMessage("LoginClusterStatus");
            v = GameMessageAudit::classify(emitter, typeOf("LoginClusterStatus"));
            CHECK(v.disposition == GameMessageAudit::DispositionConsumed && v.emitterReceivers == 1 && v.managerReceivers == 0);
            // another emitter does not have it
            MessageDispatch::Emitter other;
            v = GameMessageAudit::classify(other, typeOf("LoginClusterStatus"));
            CHECK(v.disposition == GameMessageAudit::DispositionConsumed && v.emitterReceivers == 0 && v.managerReceivers == 1);
        }

        // a static callback (connectToMessage(name, function); it cannot be removed, so the name is private to this test)
        MessageDispatch::connectToMessage("W1707CallbackMessage", [](const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &) {});
        v = GameMessageAudit::classify(emitter, typeOf("W1707CallbackMessage"));
        CHECK(v.disposition == GameMessageAudit::DispositionConsumed && v.staticCallbacks == 1);

        // the connection acted on it itself (ConnectionServerConnection::onReceive answers the lag messages)
        v = GameMessageAudit::classify(emitter, typeOf("ConnectionServerLagResponse"), "ConnectionServerConnection::onReceive");
        CHECK(v.disposition == GameMessageAudit::DispositionConsumed && v.connectionConsumer != 0);
        CHECK(GameMessageAudit::describe(v).find("ConnectionServerConnection::onReceive") != std::string::npos);
        v = GameMessageAudit::classify(emitter, typeOf("ConnectionServerLagResponse"));
        CHECK(v.disposition == GameMessageAudit::DispositionIgnoredLikeOriginal);
    }

    // a sink that acts on some names and only parses others
    struct FakeSink : public WorldSink
    {
        virtual void handleMessage(const uint8_t *, size_t) {}
        virtual std::vector<std::string> handledNames() const
        {
            std::vector<std::string> names;
            names.push_back("SceneCreateObjectByCrc");
            names.push_back("BaselinesMessage");
            names.push_back("ChatOnGetFriendsList");
            names.push_back("ChatRoomList");
            names.push_back("ChatSystemMessage");
            return names;
        }
        virtual std::vector<std::string> parseOnlyNames() const
        {
            std::vector<std::string> names;
            names.push_back("ChatOnGetFriendsList");
            names.push_back("ChatRoomList");
            return names;
        }
    };
    WorldSink *makeFakeSink() { return new FakeSink; }
    bool g_sceneExists = false;
    bool sceneExists() { return g_sceneExists; }

    void testRouterRoles()
    {
        std::printf("-- classify: the router's listener (acting, parse only, scene gating)\n");
        MessageDispatch::Emitter emitter;
        CHECK(GameMessageRouter::roleOf(typeOf("BaselinesMessage")) == GameMessageRouter::RoleNone);   // not installed
        GameMessageRouter::install(&makeFakeSink);
        std::vector<std::string> sceneNames;
        sceneNames.push_back("SceneCreateObjectByCrc");
        sceneNames.push_back("BaselinesMessage");
        GameMessageRouter::setWorldActivePredicate(&sceneExists, sceneNames);

        g_sceneExists = false;
        CHECK(GameMessageRouter::roleOf(typeOf("SceneCreateObjectByCrc")) == GameMessageRouter::RoleActsSceneInactive);
        CHECK(GameMessageRouter::roleOf(typeOf("ChatSystemMessage")) == GameMessageRouter::RoleActs);          // not a scene message: never gated
        CHECK(GameMessageRouter::roleOf(typeOf("ChatOnGetFriendsList")) == GameMessageRouter::RoleParseOnly);
        CHECK(GameMessageRouter::roleOf(typeOf("LoginEnumCluster")) == GameMessageRouter::RoleNone);
        CHECK(GameMessageRouter::listenerReceiver() != 0);

        Verdict v = GameMessageAudit::classify(emitter, typeOf("SceneCreateObjectByCrc"));
        CHECK(v.disposition == GameMessageAudit::DispositionSceneNotThere);
        CHECK(GameMessageAudit::describe(v).find("no scene exists") != std::string::npos);

        g_sceneExists = true;
        v = GameMessageAudit::classify(emitter, typeOf("SceneCreateObjectByCrc"));
        CHECK(v.disposition == GameMessageAudit::DispositionConsumed && v.routerRole == GameMessageRouter::RoleActs && v.managerReceivers == 0);
        CHECK(GameMessageAudit::describe(v).find("the object stream store") != std::string::npos);

        // a parse-and-count entry is no consumer: the original has no receiver for ChatOnGetFriendsList either, so it is dropped like the original
        v = GameMessageAudit::classify(emitter, typeOf("ChatOnGetFriendsList"));
        CHECK(v.disposition == GameMessageAudit::DispositionIgnoredLikeOriginal && v.parsedByStore && v.originalAddress == 0);
        CHECK(GameMessageAudit::describe(v).find("only the object stream store parses it") != std::string::npos);

        // but a message the original acts on (ChatRoomList: CuiChatRoomManagerListener) is a gap while only the store parses it
        v = GameMessageAudit::classify(emitter, typeOf("ChatRoomList"));
        CHECK(v.disposition == GameMessageAudit::DispositionUnhandled && v.parsedByStore && v.originalAddress == 0xa6e840u);
        CHECK(GameMessageAudit::describe(v).find("UNIMPLEMENTED") == 0);
        {
            CountingReceiver listener;
            listener.connectToMessage("ChatRoomList");
            v = GameMessageAudit::classify(emitter, typeOf("ChatRoomList"));
            CHECK(v.disposition == GameMessageAudit::DispositionConsumed && v.managerReceivers == 1 && v.parsedByStore);
        }

        GameMessageRouter::remove();
        CHECK(GameMessageRouter::roleOf(typeOf("BaselinesMessage")) == GameMessageRouter::RoleNone);
        CHECK(GameMessageRouter::listenerReceiver() == 0);
    }

    // ---- 3. noteReceived ----------------------------------------------------------------------------------------------------------------------------
    void testNoteReceived()
    {
        std::printf("-- noteReceived: one line per type and verdict, the tallies\n");
        MessageDispatch::Emitter emitter;
        GameMessageAudit::reset();
        g_lines.clear();
        GameMessageAudit::setLogSink(&captureLine);

        for (int i = 0; i < 3; ++i)
            GameMessageAudit::noteReceived(emitter, typeOf("ChatServerStatus"));
        CHECK_EQ(g_lines.size(), static_cast<size_t>(1));
        CHECK_EQ(countContaining("UNIMPLEMENTED"), 0);
        CHECK_EQ(countContaining("ChatServerStatus (0x7102b15f)"), 1);

        GameMessageAudit::noteReceived(emitter, typeOf("LoginEnumCluster"));
        GameMessageAudit::noteReceived(emitter, typeOf("LoginEnumCluster"));
        CHECK_EQ(g_lines.size(), static_cast<size_t>(2));
        CHECK_EQ(countContaining("UNIMPLEMENTED: no receiver for the game message LoginEnumCluster (0xc11c63b9)"), 1);
        CHECK_EQ(GameMessageAudit::unhandledMessageCount(), static_cast<uint64_t>(2));

        // consumed messages are tallied but never logged
        {
            CountingReceiver listener;
            listener.connectToMessage("LoginClusterStatus");
            GameMessageAudit::noteReceived(emitter, typeOf("LoginClusterStatus"));
            GameMessageAudit::noteReceived(emitter, typeOf("LoginClusterStatus"));
        }
        CHECK_EQ(g_lines.size(), static_cast<size_t>(2));
        // the unhandled verdict again after the receiver went away: already logged for the type, not written twice
        GameMessageAudit::noteReceived(emitter, typeOf("LoginClusterStatus"));
        CHECK_EQ(g_lines.size(), static_cast<size_t>(3));
        GameMessageAudit::noteReceived(emitter, typeOf("LoginClusterStatus"));
        CHECK_EQ(g_lines.size(), static_cast<size_t>(3));

        const std::vector<GameMessageAudit::Tally> tallies = GameMessageAudit::tallies();
        CHECK_EQ(tallies.size(), static_cast<size_t>(3));
        for (size_t i = 0; i < tallies.size(); ++i)
        {
            const GameMessageAudit::Tally &t = tallies[i];
            if (t.name == "ChatServerStatus")
                CHECK(t.received == 3 && t.ignoredLikeOriginal == 3 && t.consumed == 0 && t.unhandled == 0);
            else if (t.name == "LoginEnumCluster")
                CHECK(t.received == 2 && t.unhandled == 2);
            else if (t.name == "LoginClusterStatus")
                CHECK(t.received == 4 && t.consumed == 2 && t.unhandled == 2);
            else
                CHECK(false);
        }
        // sorted by name
        CHECK(tallies.size() == 3 && tallies[0].name == "ChatServerStatus" && tallies[1].name == "LoginClusterStatus" && tallies[2].name == "LoginEnumCluster");

        g_lines.clear();
        GameMessageAudit::writeSummary();
        CHECK_EQ(g_lines.size(), static_cast<size_t>(4));      // the header and one line per type
        CHECK_EQ(countContaining("LoginEnumCluster"), 1);

        GameMessageAudit::setLogSink(0);
        GameMessageAudit::reset();
        CHECK(GameMessageAudit::tallies().empty());
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    PerThreadData::install();
    testTables();
    testClassify();
    testRouterRoles();
    testNoteReceived();
    std::printf("w17_07_audit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
