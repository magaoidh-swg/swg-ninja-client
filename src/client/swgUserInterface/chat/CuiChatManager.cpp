// CuiChatManager.cpp -- see CuiChatManager.h.
#include "CuiChatManager.h"

#include "Callback.h"
#include "ConfigClientUserInterfaceChat.h"
#include "CuiChatHost.h"
#include "CuiChatText.h"
#include "GameMessageTypes.h"
#include "LocalMachineOptionManager.h"
#include "StringId.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstring>
#include <string.h>

namespace
{
    bool s_installed = false;
    int s_chatStyle = 2;
    int s_chatStyleDefault = 2;
    int s_chatWindowFontSizeDefaultIndex = 0;
    bool s_chatBoxKeyClick = false;
    bool s_chatBoxTimestamp = false;
    Callback *s_chatFontSizeCallback = nullptr;
    Callback *s_chatBoxKeyClickCallback = nullptr;
    const Unicode::String s_emptyString;

    int compareNoCase(const std::string &a, const std::string &b) { return _stricmp(a.c_str(), b.c_str()); }
}

bool CuiChatManager::isInstalled() { return s_installed; }

void CuiChatManager::install()
{
    s_chatFontSizeCallback = new Callback;
    s_chatFontSizeCallback->fetch();
    s_chatBoxKeyClickCallback = new Callback;
    s_chatBoxKeyClickCallback->fetch();

    // the original tests the UI locale against "ja" and then stores 2 into the default and the current style unconditionally
    if (CuiChatHost::get().getUiLocale() == "ja")
        s_chatStyleDefault = 0;
    s_chatWindowFontSizeDefaultIndex = ConfigClientUserInterfaceChat::getChatWindowFontSizeDefaultIndex();
    s_chatBoxKeyClick = ConfigClientUserInterfaceChat::getChatBoxKeyClick();
    s_chatStyleDefault = 2;
    s_chatStyle = 2;
    s_chatBoxTimestamp = ConfigClientUserInterfaceChat::getChatTimestampEnabled();

    const char *const section = "CuiChatManager";
    LocalMachineOptionManager::registerOption(s_chatWindowFontSizeDefaultIndex, section, "chatWindowFontSizeDefaultIndex");
    LocalMachineOptionManager::registerOption(s_chatBoxKeyClick, section, "chatBoxKeyClick");
    LocalMachineOptionManager::registerOption(s_chatBoxTimestamp, section, "chatBoxTimestamp");
    LocalMachineOptionManager::registerOption(s_chatStyle, section, "chatStyle");

    s_installed = true;
}

void CuiChatManager::remove()
{
    s_chatFontSizeCallback->release();
    s_chatFontSizeCallback = nullptr;
    s_chatBoxKeyClickCallback->release();
    s_chatBoxKeyClickCallback = nullptr;
    s_installed = false;
}

int CuiChatManager::getChatStyle() { return s_chatStyle; }
void CuiChatManager::setChatStyle(ChatStyle cs) { s_chatStyle = cs; }

bool CuiChatManager::getChatBoxKeyClick() { return s_chatBoxKeyClick; }
void CuiChatManager::setChatBoxKeyClick(bool b)
{
    s_chatBoxKeyClick = b;
    s_chatBoxKeyClickCallback->performCallback();
}
bool CuiChatManager::getChatBoxTimestamp() { return s_chatBoxTimestamp; }
void CuiChatManager::setChatBoxTimestamp(bool b) { s_chatBoxTimestamp = b; }

int CuiChatManager::getChatWindowFontSizeDefaultIndex() { return s_chatWindowFontSizeDefaultIndex; }

int CuiChatManager::getChatWindowFontSizeDefaultSize()
{
    const ConfigClientUserInterfaceChat::IntVector &sizes = ConfigClientUserInterfaceChat::getChatWindowFontSizes();
    if (sizes.empty() || s_chatWindowFontSizeDefaultIndex < 0 || s_chatWindowFontSizeDefaultIndex >= static_cast<int>(sizes.size()))
        return 0;
    return sizes[static_cast<size_t>(s_chatWindowFontSizeDefaultIndex)];
}

void CuiChatManager::setChatWindowFontSizeDefaultIndex(int index)
{
    index = std::min(index, ConfigClientUserInterfaceChat::getChatWindowFontSizesCount() - 1);
    index = std::max(index, 0);
    s_chatWindowFontSizeDefaultIndex = index;
    s_chatFontSizeCallback->performCallback();
}

bool CuiChatManager::isChatBrief() { return s_chatStyle == CS_Brief; }
bool CuiChatManager::isChatDiku() { return s_chatStyle == CS_Diku; }
bool CuiChatManager::isChatProse() { return s_chatStyle == CS_Prose; }
bool CuiChatManager::isChatBriefDefault() { return s_chatStyleDefault == CS_Brief; }
bool CuiChatManager::isChatDikuDefault() { return s_chatStyleDefault == CS_Diku; }
bool CuiChatManager::isChatProseDefault() { return s_chatStyleDefault == CS_Prose; }
void CuiChatManager::setChatBrief(bool b) { if (b) setChatStyle(CS_Brief); }
void CuiChatManager::setChatDiku(bool b) { if (b) setChatStyle(CS_Diku); }
void CuiChatManager::setChatProse(bool b) { if (b) setChatStyle(CS_Prose); }

Callback &CuiChatManager::getChatFontSizeCallback() { return *s_chatFontSizeCallback; }
Callback &CuiChatManager::getChatBoxKeyClickCallback() { return *s_chatBoxKeyClickCallback; }

ChatAvatarId CuiChatManager::emptyAvatarId()
{
    ChatAvatarId id;
    id.game.clear();
    id.galaxy.clear();
    id.name.clear();
    return id;
}

// the last '.' separates the name; a second '.' before it separates the game code from the cluster.  With ONE '.' the prefix is the CLUSTER
// (the original stores it at +0xc, the cluster member), with two dots the first part is the game code and the middle part the cluster.
ChatAvatarId CuiChatManager::parseAvatarId(const std::string &fullName)
{
    ChatAvatarId id = emptyAvatarId();
    id.name = fullName;
    if (fullName.empty())
        return id;

    const size_t lastDot = fullName.rfind('.');
    if (lastDot == std::string::npos)
        return id;

    id.name = fullName.substr(lastDot + 1);
    if (lastDot == 0)
        return id;

    const size_t secondDot = fullName.rfind('.', lastDot - 1);
    if (secondDot != std::string::npos)
    {
        id.galaxy = fullName.substr(secondDot + 1, lastDot - secondDot - 1);
        id.game = fullName.substr(0, secondDot);
    }
    else
        id.galaxy = fullName.substr(0, lastDot);
    return id;
}

ChatAvatarId CuiChatManager::getSelfAvatarId()
{
    CuiChatHost &host = CuiChatHost::get();
    std::string loginId;
    std::string clusterName;
    Unicode::String playerName;
    int64_t id = 0;
    if (!host.getPlayerPath(loginId, clusterName, playerName, id))
        return emptyAvatarId();

    std::string name = Unicode::wideToNarrow(playerName);       // the low byte of each character
    const size_t space = name.find_first_of(" ");
    if (space != std::string::npos)
        name = name.substr(0, space);

    ChatAvatarId self;
    self.game = host.getGameChatCode();
    self.galaxy = clusterName;
    self.name = name;
    return self;
}

void CuiChatManager::getShortName(const ChatAvatarId &avatarId, Unicode::String &str)
{
    const ChatAvatarId selfId = getSelfAvatarId();

    const Unicode::String namePart = StringId::decodeString(Unicode::narrowToWide(avatarId.name));

    std::string tmp;
    if (avatarId.game.empty() || compareNoCase(selfId.game, avatarId.game) == 0)
    {
        if (avatarId.galaxy.empty() || compareNoCase(selfId.galaxy, avatarId.galaxy) == 0)
        {
            // just the name part
        }
        else
            tmp = avatarId.galaxy + '.';
    }
    else
        tmp = avatarId.game + '.' + avatarId.galaxy + '.';

    str = Unicode::narrowToWide(tmp) + namePart;
}

Unicode::String CuiChatManager::getShortName(const ChatAvatarId &avatarId)
{
    Unicode::String str;
    getShortName(avatarId, str);
    return str;
}

bool CuiChatManager::constructChatAvatarId(const std::string &name, ChatAvatarId &chatAvatar)
{
    chatAvatar = parseAvatarId(name);
    if (chatAvatar.name.empty())
        return false;

    const ChatAvatarId selfId = getSelfAvatarId();
    if (chatAvatar.game.empty())
        chatAvatar.game = selfId.game;
    if (chatAvatar.galaxy.empty())
        chatAvatar.galaxy = selfId.galaxy;
    return true;
}

Unicode::String CuiChatManager::prosify(const ChatAvatarId &actor, const Unicode::String &otherText, const StringId &stringId)
{
    Unicode::String shortName;
    getShortName(actor, shortName);

    Unicode::String localText = otherText;
    if (s_chatStyle == CS_Prose)
    {
        // operator[] of an empty string is its terminator: upper-casing a 0 changes nothing
        if (!shortName.empty())
            shortName[0] = static_cast<Unicode::unicode_char_t>(CuiChatText::crtToWUpper(shortName[0]));
        if (!localText.empty())
            localText[0] = static_cast<Unicode::unicode_char_t>(CuiChatText::crtToWUpper(localText[0]));
    }

    return CuiChatHost::get().processStringId(stringId, shortName, s_emptyString, localText);
}

Unicode::String CuiChatManager::prosify(const ChatAvatarId &actor, const StringId &stringId)
{
    return prosify(actor, emptyAvatarId(), emptyAvatarId(), stringId);
}

Unicode::String CuiChatManager::prosify(const ChatAvatarId &actor, const ChatAvatarId &target, const StringId &stringId)
{
    return prosify(actor, target, emptyAvatarId(), stringId);
}

Unicode::String CuiChatManager::prosify(const ChatAvatarId &actor, const ChatAvatarId &target, const ChatAvatarId &other, const StringId &stringId)
{
    Unicode::String shortName;
    getShortName(actor, shortName);
    Unicode::String targetShortName;
    if (!target.name.empty())
        getShortName(target, targetShortName);
    Unicode::String otherShortName;
    if (!other.name.empty())
        getShortName(other, otherShortName);

    return CuiChatHost::get().processStringId(stringId, shortName, targetShortName, otherShortName);
}
