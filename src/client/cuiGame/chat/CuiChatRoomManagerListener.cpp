// CuiChatRoomManagerListener.cpp -- see CuiChatRoomManagerListener.h.
#include "CuiChatRoomManagerListener.h"

#include "ChatMessages.h"
#include "CommunityManager.h"
#include "CuiChatSystemHost.h"
#include "Emitter.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "Message.h"
#include "Receiver.h"
#include "SuiMessages.h"
#include "UnicodeUtils.h"

namespace
{
    namespace MessageNames
    {
        const char *const ChatOnAddModeratorToRoom = "ChatOnAddModeratorToRoom";
        const char *const ChatOnCreateRoom = "ChatOnCreateRoom";
        const char *const ChatOnDestroyRoom = "ChatOnDestroyRoom";
        const char *const ChatOnEnteredRoom = "ChatOnEnteredRoom";
        const char *const ChatOnInviteToRoom = "ChatOnInviteToRoom";
        const char *const ChatOnLeaveRoom = "ChatOnLeaveRoom";
        const char *const ChatOnReceiveRoomInvitation = "ChatOnReceiveRoomInvitation";
        const char *const ChatOnRemoveModeratorFromRoom = "ChatOnRemoveModeratorFromRoom";
        const char *const ChatOnSendRoomMessage = "ChatOnSendRoomMessage";
        const char *const ChatOnUninviteFromRoom = "ChatOnUninviteFromRoom";
        const char *const ChatQueryRoomResults = "ChatQueryRoomResults";
        const char *const ChatRoomList = "ChatRoomList";
        const char *const ChatRoomMessage = "ChatRoomMessage";
        const char *const CmdStartScene = "CmdStartScene";
        const char *const ChatFriendsListUpdate = "ChatFriendsListUpdate";
        const char *const ChatOnConnectAvatar = "ChatOnConnectAvatar";
        const char *const ChatOnBanAvatarFromRoom = "ChatOnBanAvatarFromRoom";
        const char *const ChatOnUnbanAvatarFromRoom = "ChatOnUnbanAvatarFromRoom";
        const char *const VerifyPlayerNameResponseMessage = "VerifyPlayerNameResponseMessage";
    }

    CuiChatRoomManagerListener::RoomManager *s_roomManager = nullptr;

    // the Listener (vtable, receiveMessage) -
    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener() : MessageDispatch::Receiver()
        {
            // the order
            connectToMessage(MessageNames::ChatOnAddModeratorToRoom);
            connectToMessage(MessageNames::ChatOnCreateRoom);
            connectToMessage(MessageNames::ChatOnDestroyRoom);
            connectToMessage(MessageNames::ChatOnEnteredRoom);
            connectToMessage(MessageNames::ChatOnInviteToRoom);
            connectToMessage(MessageNames::ChatOnLeaveRoom);
            connectToMessage(MessageNames::ChatOnReceiveRoomInvitation);
            connectToMessage(MessageNames::ChatOnRemoveModeratorFromRoom);
            connectToMessage(MessageNames::ChatOnSendRoomMessage);
            connectToMessage(MessageNames::ChatOnUninviteFromRoom);
            connectToMessage(MessageNames::ChatQueryRoomResults);
            connectToMessage(MessageNames::ChatRoomList);
            connectToMessage(MessageNames::ChatRoomMessage);
            connectToMessage(MessageNames::CmdStartScene);
            connectToMessage(MessageNames::ChatFriendsListUpdate);
            connectToMessage(MessageNames::ChatOnConnectAvatar);
            connectToMessage(MessageNames::ChatOnBanAvatarFromRoom);
            connectToMessage(MessageNames::ChatOnUnbanAvatarFromRoom);
            connectToMessage(MessageNames::VerifyPlayerNameResponseMessage);
        }
        virtual ~Listener() {}

        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            CuiChatRoomManagerListener::RoomManager &rooms = CuiChatRoomManagerListener::getRoomManager();

            if (message.isType(MessageNames::CmdStartScene))
            {
                rooms.requestRoomsRefresh();                                                 // the message body is not read
                return;
            }

            const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
            if (!envelope)
                return;
            Archive::ReadIterator ri = envelope->getReadIterator();

            if (message.isType(MessageNames::ChatOnConnectAvatar))
            {
                const ChatOnConnectAvatar msg(ri);
                (void)msg;
                CommunityManager::chatSystemConnected();
            }
            else if (message.isType(MessageNames::ChatRoomList))
            {
                const ChatRoomList msg(ri);
                rooms.receiveRoomList(msg.getRooms());
            }
            else if (message.isType(MessageNames::ChatQueryRoomResults))
            {
                const ChatQueryRoomResults msg(ri);
                rooms.receiveRoomQueryResults(msg);
            }
            else if (message.isType(MessageNames::ChatOnEnteredRoom))
            {
                const ChatOnEnteredRoom msg(ri);
                if (msg.getResult() == 0)
                    rooms.receiveOnEnteredRoom(msg);
                else
                    rooms.receiveFailedEnterRoom(msg.getSequence(), msg.getResult());
            }
            else if (message.isType(MessageNames::ChatOnLeaveRoom))
            {
                const ChatOnLeaveRoom msg(ri);
                rooms.receiveOnLeaveRoom(msg);
            }
            else if (message.isType(MessageNames::ChatRoomMessage))
            {
                const ChatRoomMessage msg(ri);
                rooms.receiveChatRoomMessage(msg);
            }
            else if (message.isType(MessageNames::ChatOnCreateRoom))
            {
                const ChatOnCreateRoom msg(ri);
                rooms.receiveOnCreateRoom(msg.getSequence(), msg.getResult(), msg.getRoom());
            }
            else if (message.isType(MessageNames::ChatOnDestroyRoom))
            {
                const ChatOnDestroyRoom msg(ri);
                rooms.receiveOnDestroyRoom(msg.getAvatar(), msg.getResult(), msg.getRoomId(), msg.getSequence());
            }
            else if (message.isType(MessageNames::ChatOnAddModeratorToRoom))
            {
                const ChatOnAddModeratorToRoom msg(ri);
                rooms.receiveOnAddModeratorToRoom(msg);
            }
            else if (message.isType(MessageNames::ChatOnRemoveModeratorFromRoom))
            {
                const ChatOnRemoveModeratorFromRoom msg(ri);
                rooms.receiveOnRemoveModeratorFromRoom(msg);
            }
            else if (message.isType(MessageNames::ChatOnReceiveRoomInvitation))
            {
                const ChatOnReceiveRoomInvitation msg(ri);
                rooms.receiveChatOnReceiveRoomInvitation(msg);
            }
            else if (message.isType(MessageNames::ChatOnSendRoomMessage))
            {
                const ChatOnSendRoomMessage msg(ri);
                rooms.receiveChatOnSendRoomMessage(msg.getResult(), msg.getSequence());
            }
            else if (message.isType(MessageNames::ChatOnInviteToRoom))
            {
                const ChatOnInviteToRoom msg(ri);
                rooms.receiveOnInviteToRoom(msg.getResult(), msg.getSequence());
            }
            else if (message.isType(MessageNames::ChatOnUninviteFromRoom))
            {
                const ChatOnUninviteFromRoom msg(ri);
                rooms.receiveOnUninviteFromRoom(msg.getResult(), msg.getSequence());
            }
            else if (message.isType(MessageNames::ChatFriendsListUpdate))
            {
                const ChatFriendsListUpdate msg(ri);
                CommunityManager::setFriendOnlineStatus(Unicode::narrowToWide(msg.getCharacterName().name), msg.getIsOnline());
            }
            else if (message.isType(MessageNames::ChatOnBanAvatarFromRoom))
            {
                const ChatOnBanAvatarFromRoom msg(ri);
                rooms.receiveOnBanAvatarFromRoom(msg);
            }
            else if (message.isType(MessageNames::ChatOnUnbanAvatarFromRoom))
            {
                const ChatOnUnbanAvatarFromRoom msg(ri);
                rooms.receiveOnUnbanAvatarFromRoom(msg);
            }
            else if (message.isType(MessageNames::VerifyPlayerNameResponseMessage))
            {
                const VerifyPlayerNameResponseMessage msg(ri);
                CommunityManager::requestVerifyPlayerNameResponse(msg.isValid(), msg.getPlayerName());
            }
        }
    };

    Listener *s_listener = nullptr;
}

// ---- the logging defaults of RoomManager ---------------------------------------------------------------------------------------------------------------------------
#define SWG_ROOM_UNIMPLEMENTED(what) CuiChatSystemHost::unimplemented("CuiChatRoomManager::" what ": the chat room message is dropped")

void CuiChatRoomManagerListener::RoomManager::requestRoomsRefresh() { SWG_ROOM_UNIMPLEMENTED("requestRoomsRefresh"); }
void CuiChatRoomManagerListener::RoomManager::receiveRoomList(const std::vector<ChatRoomData> &) { SWG_ROOM_UNIMPLEMENTED("receiveRoomList"); }
void CuiChatRoomManagerListener::RoomManager::receiveRoomQueryResults(const ChatQueryRoomResults &) { SWG_ROOM_UNIMPLEMENTED("receiveRoomQueryResults"); }
void CuiChatRoomManagerListener::RoomManager::receiveOnEnteredRoom(const ChatOnEnteredRoom &) { SWG_ROOM_UNIMPLEMENTED("receiveOnEnteredRoom"); }
void CuiChatRoomManagerListener::RoomManager::receiveFailedEnterRoom(uint32_t, uint32_t) { SWG_ROOM_UNIMPLEMENTED("receiveFailedEnterRoom"); }
void CuiChatRoomManagerListener::RoomManager::receiveOnLeaveRoom(const ChatOnLeaveRoom &) { SWG_ROOM_UNIMPLEMENTED("receiveOnLeaveRoom"); }
void CuiChatRoomManagerListener::RoomManager::receiveChatRoomMessage(const ChatRoomMessage &) { SWG_ROOM_UNIMPLEMENTED("receiveChatRoomMessage"); }
void CuiChatRoomManagerListener::RoomManager::receiveOnCreateRoom(uint32_t, uint32_t, const ChatRoomData &) { SWG_ROOM_UNIMPLEMENTED("receiveOnCreateRoom"); }
void CuiChatRoomManagerListener::RoomManager::receiveOnDestroyRoom(const ChatAvatarId &, uint32_t, uint32_t, uint32_t) { SWG_ROOM_UNIMPLEMENTED("receiveOnDestroyRoom"); }
void CuiChatRoomManagerListener::RoomManager::receiveOnAddModeratorToRoom(const ChatOnAddModeratorToRoom &) { SWG_ROOM_UNIMPLEMENTED("receiveOnAddModeratorToRoom"); }
void CuiChatRoomManagerListener::RoomManager::receiveOnRemoveModeratorFromRoom(const ChatOnRemoveModeratorFromRoom &) { SWG_ROOM_UNIMPLEMENTED("receiveOnRemoveModeratorFromRoom"); }
void CuiChatRoomManagerListener::RoomManager::receiveChatOnReceiveRoomInvitation(const ChatOnReceiveRoomInvitation &) { SWG_ROOM_UNIMPLEMENTED("receiveChatOnReceiveRoomInvitation"); }
void CuiChatRoomManagerListener::RoomManager::receiveChatOnSendRoomMessage(uint32_t, uint32_t) { SWG_ROOM_UNIMPLEMENTED("receiveChatOnSendRoomMessage"); }
void CuiChatRoomManagerListener::RoomManager::receiveOnInviteToRoom(uint32_t, uint32_t) { SWG_ROOM_UNIMPLEMENTED("receiveOnInviteToRoom"); }
void CuiChatRoomManagerListener::RoomManager::receiveOnUninviteFromRoom(uint32_t, uint32_t) { SWG_ROOM_UNIMPLEMENTED("receiveOnUninviteFromRoom"); }
void CuiChatRoomManagerListener::RoomManager::receiveOnBanAvatarFromRoom(const ChatOnBanAvatarFromRoom &) { SWG_ROOM_UNIMPLEMENTED("receiveOnBanAvatarFromRoom"); }
void CuiChatRoomManagerListener::RoomManager::receiveOnUnbanAvatarFromRoom(const ChatOnUnbanAvatarFromRoom &) { SWG_ROOM_UNIMPLEMENTED("receiveOnUnbanAvatarFromRoom"); }

#undef SWG_ROOM_UNIMPLEMENTED

void CuiChatRoomManagerListener::setRoomManager(RoomManager *roomManager) { s_roomManager = roomManager; }

CuiChatRoomManagerListener::RoomManager &CuiChatRoomManagerListener::getRoomManager()
{
    static RoomManager defaultRoomManager;
    return s_roomManager ? *s_roomManager : defaultRoomManager;
}

void CuiChatRoomManagerListener::install() { s_listener = new Listener; }

void CuiChatRoomManagerListener::remove()
{
    delete s_listener;
    s_listener = nullptr;
}

bool CuiChatRoomManagerListener::isInstalled() { return s_listener != nullptr; }
MessageDispatch::Receiver *CuiChatRoomManagerListener::getReceiver() { return s_listener; }
