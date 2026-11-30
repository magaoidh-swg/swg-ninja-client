// SwgCuiChatWindowRoomCallbacks.h -- the chat room receivers of SwgCuiChatWindow: the window's answers to the thirteen CuiChatRoomManager events and the four room id changes
// the callbacks the constructor connects to the manager's transceivers.  In the original they are members of SwgCuiChatWindow; they need the chat room manager
// (cuiGame/chat) and the tab editor (this library), which the window's own library cannot link, so they live here as functions of the window.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATWINDOWROOMCALLBACKS_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATWINDOWROOMCALLBACKS_H

#include "Unicode.h"

#include <cstdint>

class CuiChatAvatarId;
class CuiChatRoomDataNode;
class CuiChatRoomMessage;
class SwgCuiChatWindowMediator;
struct ChatAvatarId;

namespace SwgCuiChatWindowRoomCallbacks
{
    void roomPrefix(const CuiChatRoomDataNode &node, Unicode::String &text);

    void onCreated(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node);
    void onDestroyed(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node, const ChatAvatarId &destroyer);
    void onPlanetRoomIdChanged(SwgCuiChatWindowMediator &window);
    void onGroupRoomIdChanged(SwgCuiChatWindowMediator &window);
    void onGuildRoomIdChanged(SwgCuiChatWindowMediator &window);
    void onNamedRoomIdChanged(SwgCuiChatWindowMediator &window, uint32_t roomId);
    void onMessageReceived(SwgCuiChatWindowMediator &window, const CuiChatRoomMessage &message);
    void onSelfEnteredNoEditor(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node);
    void onSelfEntered(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node);
    void onOtherEntered(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node, const ChatAvatarId &avatar);
    void onModeratorAdded(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node, const ChatAvatarId &avatar);
    void onModeratorRemoved(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node, const ChatAvatarId &avatar);
    void removeRoomChannel(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node, bool announce);
    void onSelfLeft(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node);
    void onSelfLeftWithTabEditor(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node, bool announce);
    void onOtherLeft(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node, const ChatAvatarId &avatar);
}

#endif
