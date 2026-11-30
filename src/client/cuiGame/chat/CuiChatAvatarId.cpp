// CuiChatAvatarId.cpp -- see CuiChatAvatarId.h.
#include "CuiChatAvatarId.h"

#include "CuiChatManager.h"

#include <string.h>
#include <tuple>

namespace
{
    bool equalNoCase(const std::string &a, const std::string &b) { return _stricmp(a.c_str(), b.c_str()) == 0; }
}

namespace CuiChatRoomAvatar
{
    // the three _stricmp calls in order game, cluster, name
    bool equals(const ChatAvatarId &a, const ChatAvatarId &b)
    {
        return equalNoCase(a.game, b.game) && equalNoCase(a.galaxy, b.galaxy) && equalNoCase(a.name, b.name);
    }

    // std::string::operator< on game, then (when the games are equal) cluster, then name
    bool less(const ChatAvatarId &a, const ChatAvatarId &b)
    {
        return std::tie(a.game, a.galaxy, a.name) < std::tie(b.game, b.galaxy, b.name);
    }

    ChatAvatarId empty() { return CuiChatManager::emptyAvatarId(); }

    ChatAvatarId fromString(const std::string &fullName) { return CuiChatManager::parseAvatarId(fullName); }

    // game + '.' + cluster + '.' + name
    std::string getFullName(const ChatAvatarId &id) { return id.game + '.' + id.galaxy + '.' + id.name; }
}

// ChatAvatarId (empty strings) and the default NetworkId
CuiChatAvatarId::CuiChatAvatarId() : chatId(CuiChatRoomAvatar::empty()), networkId() {}

CuiChatAvatarId::CuiChatAvatarId(const ChatAvatarId &id) : chatId(id), networkId() {}

CuiChatAvatarId::CuiChatAvatarId(const ChatAvatarId &id, const NetworkId &nid) : chatId(id), networkId(nid) {}

bool CuiChatAvatarId::operator==(const CuiChatAvatarId &rhs) const { return CuiChatRoomAvatar::equals(chatId, rhs.chatId); }

// the order of the member lists (std::sort)
bool CuiChatAvatarId::operator<(const CuiChatAvatarId &rhs) const { return CuiChatRoomAvatar::less(chatId, rhs.chatId); }
