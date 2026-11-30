// CuiChatRoomManagerListener.h -- the receiver of the chat system messages: the server tells the client that the chat system is connected, which friends came online,
// which chat rooms exist and what is said in them, and the listener fans each message out to the chat room manager, the community manager and the chat window.
//
#ifndef SWG_CLIENT_CUIGAME_CHAT_CUICHATROOMMANAGERLISTENER_H
#define SWG_CLIENT_CUIGAME_CHAT_CUICHATROOMMANAGERLISTENER_H

#include "GameMessageTypes.h"

#include <cstdint>
#include <vector>

class ChatOnAddModeratorToRoom;
class ChatOnBanAvatarFromRoom;
class ChatOnEnteredRoom;
class ChatOnLeaveRoom;
class ChatOnReceiveRoomInvitation;
class ChatOnRemoveModeratorFromRoom;
class ChatOnUnbanAvatarFromRoom;
class ChatQueryRoomResults;
class ChatRoomMessage;
namespace MessageDispatch { class Receiver; }

class CuiChatRoomManagerListener
{
public:
    // The entry points of CuiChatRoomManager (package) the listener calls.  The default implementation of every method logs UNIMPLEMENTED once.
    class RoomManager
    {
    public:
        virtual ~RoomManager() {}
        virtual void requestRoomsRefresh();
        virtual void receiveRoomList(const std::vector<ChatRoomData> &rooms);
        virtual void receiveRoomQueryResults(const ChatQueryRoomResults &msg);
        virtual void receiveOnEnteredRoom(const ChatOnEnteredRoom &msg);
        virtual void receiveFailedEnterRoom(uint32_t sequence, uint32_t result);
        virtual void receiveOnLeaveRoom(const ChatOnLeaveRoom &msg);
        virtual void receiveChatRoomMessage(const ChatRoomMessage &msg);
        virtual void receiveOnCreateRoom(uint32_t sequence, uint32_t result, const ChatRoomData &room);
        virtual void receiveOnDestroyRoom(const ChatAvatarId &destroyer, uint32_t result, uint32_t roomId, uint32_t sequence);
        virtual void receiveOnAddModeratorToRoom(const ChatOnAddModeratorToRoom &msg);
        virtual void receiveOnRemoveModeratorFromRoom(const ChatOnRemoveModeratorFromRoom &msg);
        virtual void receiveChatOnReceiveRoomInvitation(const ChatOnReceiveRoomInvitation &msg);
        virtual void receiveChatOnSendRoomMessage(uint32_t result, uint32_t sequence);
        virtual void receiveOnInviteToRoom(uint32_t result, uint32_t sequence);
        virtual void receiveOnUninviteFromRoom(uint32_t result, uint32_t sequence);
        virtual void receiveOnBanAvatarFromRoom(const ChatOnBanAvatarFromRoom &msg);
        virtual void receiveOnUnbanAvatarFromRoom(const ChatOnUnbanAvatarFromRoom &msg);
    };

    static void setRoomManager(RoomManager *roomManager);                  // 0 restores the logging default
    static RoomManager &getRoomManager();

    static void install();
    static void remove();
    static bool isInstalled();
    static MessageDispatch::Receiver *getReceiver();                       // the Listener, for tests
};

#endif
