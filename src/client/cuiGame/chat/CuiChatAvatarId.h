// CuiChatAvatarId.h -- a chat avatar id (game / cluster / name) together with the avatar's NetworkId: what the chat room data nodes keep in their member,
// invitee, moderator and banned lists.
//
#ifndef SWG_CLIENT_CUIGAME_CHAT_CUICHATAVATARID_H
#define SWG_CLIENT_CUIGAME_CHAT_CUICHATAVATARID_H

#include "GameMessageTypes.h"
#include "NetworkId.h"

#include <string>

namespace CuiChatRoomAvatar
{
    // all three parts equal ignoring case
    bool equals(const ChatAvatarId &a, const ChatAvatarId &b);
    // strictly less in (game, galaxy, name) order
    bool less(const ChatAvatarId &a, const ChatAvatarId &b);
    // a ChatAvatarId with three empty strings (ChatAvatarId)
    ChatAvatarId empty();
    // the original's "ChatAvatarId(const std::string &)": "[[game.]cluster.]name", split at the LAST dots (see CuiChatManager::parseAvatarId)
    ChatAvatarId fromString(const std::string &fullName);
    // "game.cluster.name"
    std::string getFullName(const ChatAvatarId &id);
}

class CuiChatAvatarId
{
public:
    CuiChatAvatarId();
    explicit CuiChatAvatarId(const ChatAvatarId &id);
    CuiChatAvatarId(const ChatAvatarId &id, const NetworkId &networkId);

    ChatAvatarId chatId;        // +0x00
    NetworkId networkId;        // +0x28

    bool operator==(const CuiChatAvatarId &rhs) const;
    bool operator!=(const CuiChatAvatarId &rhs) const { return !(*this == rhs); }
    bool operator<(const CuiChatAvatarId &rhs) const;                           // on the chat ids
};

#endif
