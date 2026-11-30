// SwgCuiChatRoomsNodeQueries.h -- the room data node queries the chat room screens use: whether a (short or full) avatar name is a member, an invitee, a moderator or banned
// in a room.  CuiChatRoomDataNode::isMember (list +0xa0), isInvitee (+0xac), isModerator (+0xb8), isBanned
// (+0xc4).  Each parses the name with ChatAvatarId(const std::string &), wraps it in a CuiChatAvatarId with the invalid NetworkId and searches the list
// with findAvatarInList -- which CuiChatRoomDataNode::findAvatarInRoom does for the same lists, so these are its four list faces.  (The four
// functions sit in the plan range of next to CuiPopupHelp, "chat room data node translation unit", unclaimed there.)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATROOMSNODEQUERIES_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATROOMSNODEQUERIES_H

#include "CuiChatRoomDataNode.h"

#include <string>

namespace SwgCuiChatRoomsNodeQueries
{
    inline bool inList(const CuiChatRoomDataNode &node, const std::string &avatarName, CuiChatRoomDataNode::AvatarListType list)
    {
        CuiChatAvatarId found;
        return node.findAvatarInRoom(avatarName, found, list);
    }
    inline bool isMember(const CuiChatRoomDataNode &node, const std::string &avatarName) { return inList(node, avatarName, CuiChatRoomDataNode::ALT_members); }
    inline bool isInvitee(const CuiChatRoomDataNode &node, const std::string &avatarName) { return inList(node, avatarName, CuiChatRoomDataNode::ALT_invitees); }
    inline bool isModerator(const CuiChatRoomDataNode &node, const std::string &avatarName) { return inList(node, avatarName, CuiChatRoomDataNode::ALT_moderators); }
    inline bool isBanned(const CuiChatRoomDataNode &node, const std::string &avatarName) { return inList(node, avatarName, CuiChatRoomDataNode::ALT_banned); }
}

#endif
