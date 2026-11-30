// w9_07_chat_room_host_test -- the CuiChatHost binding: the three room members (sendToRoom, findChatRoomShortPath = findRoomNode +
// getRoomShortPath, enterChatRoom) reach CuiChatRoomManager; every other member still goes to the previous host.
// It also covers the listener path the client runs (CuiChatRoomManagerListener -> CuiChatRoomManager through CuiChatRoomBindings' adapter).
#include "ChatRoomTestSupport.h"
#include "CuiChatHost.h"
#include "CuiChatRoomBindings.h"
#include "CuiChatRoomManagerListener.h"
#include "Emitter.h"
#include "GameMessageEnvelope.h"
#include "GroundSceneMessages.h"
#include "TestHarness.h"

using namespace ChatRoomTest;

namespace
{
    typedef CuiChatRoomManager M;
}

int main()
{
    TestHost host;
    M::resetForTest();
    M::setHost(&host);

    M::RoomDataVector rooms;
    ChatRoomData lobby;
    lobby.roomId = 4;
    lobby.path = "SWG.Bria.Chat.lobby";
    rooms.push_back(lobby);
    ChatRoomData planet;
    planet.roomId = 2;
    planet.path = "SWG.Bria.tatooine.Planet";
    rooms.push_back(planet);
    M::receiveRoomList(rooms);
    host.sent.clear();

    // without the binding the default host answers "no room is known" (and logs UNIMPLEMENTED once)
    std::string shortPath;
    CHECK(!CuiChatHost::get().findChatRoomShortPath("lobby", shortPath));

    CuiChatRoomBindings::installChatHostBinding();
    CHECK(CuiChatRoomBindings::isChatHostBindingInstalled());

    // findChatRoomShortPath: found rooms give their short path (the "game.", "cluster.", "planet." and "Chat." prefixes removed), unknown names are false
    CHECK(CuiChatHost::get().findChatRoomShortPath("lobby", shortPath));
    CHECK_STR(shortPath.c_str(), "lobby");
    CHECK(CuiChatHost::get().findChatRoomShortPath("SWG.Bria.tatooine.Planet", shortPath));
    CHECK_STR(shortPath.c_str(), "Planet");
    shortPath = "unchanged";
    CHECK(!CuiChatHost::get().findChatRoomShortPath("nosuchroom", shortPath));
    CHECK_STR(shortPath.c_str(), "unchanged");

    // enterChatRoom: ChatEnterRoomById for a known room
    CuiChatHost::get().enterChatRoom("lobby", Unicode::String());
    CHECK_EQ(static_cast<int>(host.sent.size()), 1);
    CHECK_STR(host.last()->type.c_str(), "ChatEnterRoomById");
    CHECK_EQ(host.last()->roomId, 4u);
    // ... and a ChatCreateRoom for an unknown one
    CuiChatHost::get().enterChatRoom("brandnew", Unicode::String());
    CHECK_EQ(static_cast<int>(host.sent.size()), 2);
    CHECK_STR(host.last()->type.c_str(), "ChatCreateRoom");
    CHECK_STR(host.last()->text.c_str(), "brandnew");

    // sendToRoom
    CuiChatHost::get().sendToRoom(4, wide("hello"), wide("oob"));
    CHECK_EQ(static_cast<int>(host.sent.size()), 3);
    CHECK_STR(host.last()->type.c_str(), "ChatSendToRoom");
    CHECK_EQ(host.last()->roomId, 4u);
    CHECK_STR(narrow(host.last()->message).c_str(), "hello");
    CHECK_STR(narrow(host.last()->outOfBand).c_str(), "oob");

    // the other members still reach the host that was installed before (the default one here)
    int hour = -1, minute = -1, second = -1;
    CuiChatHost::get().getLocalTime(hour, minute, second);
    CHECK(hour >= 0 && hour < 24);
    CHECK(minute >= 0 && minute < 60);
    CHECK(second >= 0 && second < 62);

    // the network binding: a server message arriving at the ground scene reaches the manager (ChatOnSendRoomMessage is a type the scene does not register itself)
    {
        Probe<M::Messages::StatusMessage> status;
        GroundSceneMessages::clearExternalHandlers();
        CuiChatRoomBindings::registerNetworkHandlers();
        GroundSceneMessages scene;
        M::sendToRoom(4, wide("again"), wide(""));                         // request sequence 2 (the first one went out above)
        const uint32_t sequence = host.last()->sequence;
        const ChatOnSendRoomMessage answer(sequence, 0x10);
        Archive::ByteStream bytes = answer.pack();
        CHECK(scene.handleMessage(bytes.getBuffer(), bytes.getSize()) == GroundSceneMessages::Result::Handled);
        CHECK_EQ(static_cast<int>(status.log.size()), 1);
        if (!status.log.empty())
            CHECK_STR(status.log[0].c_str(), "0/0:send_err_insufficient_privs_prose|SWG.Bria.Chat.lobby|");

        // a type the scene only parses itself (regNoop: ChatRoomList, ChatOnEnteredRoom, ChatRoomMessage, ...) reaches the manager as well
        CHECK(M::findRoomNode(9u) == nullptr);
        M::RoomDataVector more;
        ChatRoomData added;
        added.roomId = 9;
        added.path = "SWG.Bria.Chat.added";
        more.push_back(added);
        const ChatRoomList list(more);
        Archive::ByteStream listBytes = list.pack();
        CHECK(scene.handleMessage(listBytes.getBuffer(), listBytes.getSize()) == GroundSceneMessages::Result::Handled);
        const CuiChatRoomDataNode *const addedNode = M::findRoomNode(9u);
        CHECK(addedNode != nullptr);
        if (addedNode)
            CHECK_STR(addedNode->data.path.c_str(), "SWG.Bria.Chat.added");
        GroundSceneMessages::clearExternalHandlers();

        // without the external handlers the scene parses the type and leaves the manager alone
        GroundSceneMessages plainScene;
        more[0].roomId = 10;
        more[0].path = "SWG.Bria.Chat.ignored";
        const ChatRoomList ignored(more);
        Archive::ByteStream ignoredBytes = ignored.pack();
        CHECK(plainScene.handleMessage(ignoredBytes.getBuffer(), ignoredBytes.getSize()) == GroundSceneMessages::Result::Handled);
        CHECK(M::findRoomNode(10u) == nullptr);
    }

    // the retail path the client runs -- the listener (connected to the message names) with the manager as its RoomManager.
    // A packed server message emitted on any emitter (the connection server connection's, in the client) reaches the manager through MessageDispatch.
    {
        CHECK(!CuiChatRoomManagerListener::isInstalled());
        CuiChatRoomBindings::installListener();
        CHECK(CuiChatRoomManagerListener::isInstalled());
        MessageDispatch::Emitter connection;

        CHECK(M::findRoomNode(11u) == nullptr);
        M::RoomDataVector more;
        ChatRoomData added;
        added.roomId = 11;
        added.path = "SWG.Bria.Chat.listener";
        more.push_back(added);
        connection.emitMessage(GameMessageEnvelope(ChatRoomList(more)));
        const CuiChatRoomDataNode *const addedNode = M::findRoomNode(11u);
        CHECK(addedNode != nullptr);
        if (addedNode)
            CHECK_STR(addedNode->data.path.c_str(), "SWG.Bria.Chat.listener");

        // an answer to a request reaches the manager's request history (the same status line as through the external handler above)
        Probe<M::Messages::StatusMessage> status;
        M::sendToRoom(4, wide("third"), wide(""));
        const uint32_t sequence = host.last()->sequence;
        connection.emitMessage(GameMessageEnvelope(ChatOnSendRoomMessage(sequence, 0x10)));
        CHECK_EQ(static_cast<int>(status.log.size()), 1);
        if (!status.log.empty())
            CHECK_STR(status.log[0].c_str(), "0/0:send_err_insufficient_privs_prose|SWG.Bria.Chat.lobby|");

        // after removeListener nothing is delivered any more
        CuiChatRoomBindings::removeListener();
        CHECK(!CuiChatRoomManagerListener::isInstalled());
        more[0].roomId = 12;
        more[0].path = "SWG.Bria.Chat.afterRemove";
        connection.emitMessage(GameMessageEnvelope(ChatRoomList(more)));
        CHECK(M::findRoomNode(12u) == nullptr);
    }

    // removing the binding restores the previous behaviour
    CuiChatRoomBindings::removeChatHostBinding();
    CHECK(!CuiChatRoomBindings::isChatHostBindingInstalled());
    CHECK(!CuiChatHost::get().findChatRoomShortPath("lobby", shortPath));

    M::setHost(nullptr);
    M::resetForTest();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
