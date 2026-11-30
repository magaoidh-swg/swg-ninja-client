// SwgCuiChatWindowChannelId.cpp -- SwgCuiChatWindow::ChannelId, see SwgCuiChatWindowTypes.h.
#include "SwgCuiChatWindowTypes.h"

#include "CuiChatHost.h"
#include "StringId.h"
#include "UnicodeUtils.h"

namespace
{
    const char *const s_chatTabNamesStringFile = "chat_tab_names";

    // the "ui" table ids of the predefined channels' display names (initialisers)
    const StringId &channelIdString(SwgCuiChatWindow::ChannelType type)
    {
        static const StringId none("ui", "chat_channelid_none");
        static const StringId spatial("ui", "chat_channelid_spatial");
        static const StringId planet("ui", "chat_channelid_planet");
        static const StringId combat("ui", "chat_channelid_combat");
        static const StringId systemMessage("ui", "chat_channelid_systemmessage");
        static const StringId instantMessage("ui", "chat_channelid_instantmessage");
        static const StringId group("ui", "chat_channelid_group");
        static const StringId matchMaking("ui", "chat_channelid_match_making");
        static const StringId guild("ui", "chat_channelid_guild");
        static const StringId quest("ui", "chat_channelid_quest");
        switch (type)
        {
        case SwgCuiChatWindow::CT_spatial: return spatial;
        case SwgCuiChatWindow::CT_planet: return planet;
        case SwgCuiChatWindow::CT_combat: return combat;
        case SwgCuiChatWindow::CT_systemMessage: return systemMessage;
        case SwgCuiChatWindow::CT_instantMessage: return instantMessage;
        case SwgCuiChatWindow::CT_group: return group;
        case SwgCuiChatWindow::CT_matchMaking: return matchMaking;
        case SwgCuiChatWindow::CT_guild: return guild;
        case SwgCuiChatWindow::CT_quest: return quest;
        default: return none;
        }
    }
}

SwgCuiChatWindow::ChannelId::ChannelId() : type(CT_none), lowerName(), name(), displayName(), isPublic(true)
{
    updateDefaultName();
}

SwgCuiChatWindow::ChannelId::ChannelId(ChannelType type_) : type(type_), lowerName(), name(), displayName(), isPublic(true)
{
    updateDefaultName();
}

SwgCuiChatWindow::ChannelId::ChannelId(ChannelType type_, const std::string &name_) : type(type_), lowerName(Unicode::toLower(name_)), name(name_), displayName(), isPublic(true)
{
    updateDisplayName();
}

SwgCuiChatWindow::ChannelId::ChannelId(ChannelType type_, const std::string &name_, bool isPublic_)
    : type(type_), lowerName(Unicode::toLower(name_)), name(name_), displayName(), isPublic(isPublic_)
{
    updateDisplayName();
}

// the comparison of the lower case names is std::string's: bytes, then length
bool SwgCuiChatWindow::ChannelId::operator<(const ChannelId &rhs) const
{
    if (type < rhs.type)
        return true;
    if (type == rhs.type)
        return lowerName.compare(rhs.lowerName) < 0;
    return false;
}

void SwgCuiChatWindow::ChannelId::setName(const std::string &name_)
{
    name = name_;
    lowerName = Unicode::toLower(name_);
    updateDisplayName();
}

void SwgCuiChatWindow::ChannelId::updateDefaultName()
{
    switch (type)
    {
    case CT_none: setName("none"); break;
    case CT_chatRoom:
    case CT_named: updateDisplayName(); break;
    case CT_spatial: setName("spatial"); break;
    case CT_planet: setName("planet"); break;
    case CT_combat: setName("combat"); break;
    case CT_systemMessage: setName("system"); break;
    case CT_instantMessage: setName("im"); break;
    case CT_group: setName("group"); break;
    case CT_matchMaking: setName("matchMaking"); break;
    case CT_guild: setName("guild"); break;
    case CT_quest: setName("quest"); break;
    default: break;
    }
}

void SwgCuiChatWindow::ChannelId::updateDisplayName()
{
    switch (type)
    {
    case CT_chatRoom:
    {
        std::string shortPath;
        if (!CuiChatHost::get().findChatRoomShortPath(name, shortPath))
            return;
        // the chat tab names string file knows the short path; otherwise the path itself is shown
        const StringId lookup(s_chatTabNamesStringFile, Unicode::toLower(shortPath));
        if (!lookup.localize(displayName))
            displayName = Unicode::narrowToWide(shortPath);
        break;
    }
    case CT_named:
    {
        if (name.empty())
            return;
        size_t dot = name.rfind('.');
        if (dot == 0 || dot == std::string::npos || dot >= name.length() - 1)
            return;
        ++dot;
        const StringId lookup(s_chatTabNamesStringFile, Unicode::toLower(name.substr(dot)));
        if (!lookup.localize(displayName))
            displayName = Unicode::narrowToWide(name.substr(dot));
        break;
    }
    case CT_none:
    case CT_spatial:
    case CT_planet:
    case CT_combat:
    case CT_systemMessage:
    case CT_instantMessage:
    case CT_group:
    case CT_matchMaking:
    case CT_guild:
    case CT_quest:
        displayName = CuiChatHost::get().localize(channelIdString(type));
        break;
    default:
        break;
    }
}
