// SwgCuiChatWindowRoomCallbacks.cpp -- see SwgCuiChatWindowRoomCallbacks.h.
#include "SwgCuiChatWindowRoomCallbacks.h"

#include "ClientTextManager.h"
#include "CuiChatAvatarId.h"
#include "CuiChatHost.h"
#include "CuiChatManager.h"
#include "CuiChatRoomDataNode.h"
#include "CuiChatRoomManager.h"
#include "CuiWorkspace.h"
#include "ProsePackageManagerClient.h"
#include "StringId.h"
#include "SwgCuiChatWindowMediator.h"
#include "SwgCuiChatWindowTabEditor.h"
#include "UnicodeUtils.h"

#include <string>
#include <vector>

namespace
{
    typedef SwgCuiChatWindow::ChannelId ChannelId;
    typedef SwgCuiChatWindow::Tab Tab;

    // the "ui_chatroom" StringIds (each table / text read from its static initialiser)
    const StringId &created() { static const StringId id("ui_chatroom", "created"); return id; }
    const StringId &destroyedSelf() { static const StringId id("ui_chatroom", "destroyed_self"); return id; }
    const StringId &destroyedOtherProse() { static const StringId id("ui_chatroom", "destroyed_other_prose"); return id; }
    const StringId &selfJoin() { static const StringId id("ui_chatroom", "self_join"); return id; }
    const StringId &selfLeft() { static const StringId id("ui_chatroom", "self_left"); return id; }
    const StringId &otherEnteredProse() { static const StringId id("ui_chatroom", "other_entered_prose"); return id; }
    const StringId &otherLeftProse() { static const StringId id("ui_chatroom", "other_left_prose"); return id; }
    const StringId &selfModeratorAdded() { static const StringId id("ui_chatroom", "self_moderator_added"); return id; }
    const StringId &otherModeratorAddedProse() { static const StringId id("ui_chatroom", "other_moderator_added_prose"); return id; }
    const StringId &selfModeratorRemoved() { static const StringId id("ui_chatroom", "self_moderator_removed"); return id; }
    const StringId &otherModeratorRemovedProse() { static const StringId id("ui_chatroom", "other_moderator_removed_prose"); return id; }

    Unicode::String localize(const StringId &id) { return CuiChatHost::get().localize(id); }

    // the windows of a scene type
    void windowsOf(int sceneType, std::vector<SwgCuiChatWindowMediator *> &windows) { SwgCuiChatWindowMediator::getWindows(sceneType, windows); }

    bool isRootOf(SwgCuiChatWindowMediator &window, int sceneType)
    {
        std::vector<SwgCuiChatWindowMediator *> windows;
        windowsOf(sceneType, windows);
        return !windows.empty() && windows.front() == &window;
    }

    // the TabEditor of the window's workspace (with the type descriptor)
    SwgCuiChatWindowTabEditor *findTabEditor(SwgCuiChatWindowMediator &window)
    {
        CuiWorkspaceHost *const workspace = window.getContainingWorkspace();           // +0x2c
        if (!workspace)
            return nullptr;
        return dynamic_cast<SwgCuiChatWindowTabEditor *>(workspace->findMediatorByType(typeid(SwgCuiChatWindowTabEditor)));
    }

    // the root window of its scene type opens a tab on `type` when no window of the scene has one; `extra` (instant messages for the group tab) joins it
    void ensureChannelTab(SwgCuiChatWindowMediator &window, SwgCuiChatWindow::ChannelType type, SwgCuiChatWindow::ChannelType extra)
    {
        const int sceneType = window.getSceneType();                                   // +0xe4
        if (!isRootOf(window, sceneType))
            return;
        const ChannelId channel(type);
        bool found = false;
        std::vector<SwgCuiChatWindowMediator *> windows;
        windowsOf(sceneType, windows);
        for (size_t w = 0; w < windows.size(); ++w)
        {
            SwgCuiChatWindow &core = windows[w]->getCore();
            for (int i = 0; i < core.getTabCount(); ++i)
                if (core.getTab(i)->getDefaultChannel() == channel)                   // tab +0x14 type and +0x18 lower name
                {
                    found = true;
                    break;
                }
        }
        if (!found)
        {
            Tab *const tab = window.addTab(channel, Unicode::String());                // with an empty value
            if (extra != SwgCuiChatWindow::CT_none)
                tab->addChannel(ChannelId(extra));
        }
        window.updateParserChatRoom();
    }
}

void SwgCuiChatWindowRoomCallbacks::roomPrefix(const CuiChatRoomDataNode &node, Unicode::String &text)
{
    std::string shortPath;
    CuiChatRoomManager::getRoomShortPath(node, shortPath);
    static const Unicode::String s_close = Unicode::narrowToWide("] ");                // built on first use
    text.push_back(static_cast<Unicode::unicode_char_t>('['));                         // 0x5b
    text += Unicode::narrowToWide(shortPath);
    text += s_close;
}

void SwgCuiChatWindowRoomCallbacks::onCreated(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node)
{
    Unicode::String text;
    roomPrefix(node, text);
    text += localize(created());
    window.getCore().appendTextToDefaultChannel(text);
}

void SwgCuiChatWindowRoomCallbacks::onDestroyed(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node, const ChatAvatarId &destroyer)
{
    const ChatAvatarId self = CuiChatManager::getSelfAvatarId();
    Unicode::String text;
    roomPrefix(node, text);
    bool announce = false;
    if (!CuiChatRoomAvatar::equals(self, destroyer))
        text += CuiChatManager::prosify(destroyer, destroyedOtherProse());
    else
    {
        text += localize(destroyedSelf());
        announce = true;
    }
    const ChannelId channel(SwgCuiChatWindow::CT_chatRoom, node.getFullPath());
    SwgCuiChatWindow &core = window.getCore();
    for (int i = 0; i < core.getTabCount(); ++i)
        if (core.getTab(i)->hasChannel(channel))
        {
            announce = true;
            break;
        }
    onSelfLeftWithTabEditor(window, node, false);
    if (announce)
        core.appendTextToDefaultChannel(text);
}

void SwgCuiChatWindowRoomCallbacks::onPlanetRoomIdChanged(SwgCuiChatWindowMediator &window)
{
    window.updateParserChatRoom();
}

void SwgCuiChatWindowRoomCallbacks::onGroupRoomIdChanged(SwgCuiChatWindowMediator &window)
{
    ensureChannelTab(window, SwgCuiChatWindow::CT_group, SwgCuiChatWindow::CT_instantMessage);      // 7, then 6
}

void SwgCuiChatWindowRoomCallbacks::onGuildRoomIdChanged(SwgCuiChatWindowMediator &window)
{
    ensureChannelTab(window, SwgCuiChatWindow::CT_guild, SwgCuiChatWindow::CT_none);   // 9
}

// the root window of the CURRENT scene type; a tab whose default channel is a named room of the same display name takes the room's channel
void SwgCuiChatWindowRoomCallbacks::onNamedRoomIdChanged(SwgCuiChatWindowMediator &window, uint32_t roomId)
{
    const int sceneType = CuiChatHost::get().isSpaceScene() ? 1 : 0;
    if (!isRootOf(window, sceneType))
        return;
    const CuiChatRoomDataNode *const node = CuiChatRoomManager::findRoomNode(roomId);
    if (!node)
        return;
    const ChannelId named(SwgCuiChatWindow::CT_named, node->getFullPath());
    bool found = false;
    std::vector<SwgCuiChatWindowMediator *> windows;
    windowsOf(sceneType, windows);
    for (size_t w = 0; w < windows.size(); ++w)
    {
        SwgCuiChatWindow &core = windows[w]->getCore();
        for (int i = 0; i < core.getTabCount(); ++i)
        {
            Tab *const tab = core.getTab(i);
            if (tab->getDefaultChannel().type == named.type && tab->getDefaultChannel().getDisplayName() == named.getDisplayName())   // +0x14, +0x30
            {
                tab->setDefaultChannel(named);
                found = true;
                break;
            }
        }
    }
    if (!found)
        window.addTab(named, Unicode::String());
    window.updateParserChatRoom();
}

void SwgCuiChatWindowRoomCallbacks::onMessageReceived(SwgCuiChatWindowMediator &window, const CuiChatRoomMessage &message)
{
    const CuiChatRoomDataNode *const node = CuiChatRoomManager::findRoomNode(message.roomId);
    if (!node)
        return;
    Unicode::String text;
    if (!CuiChatRoomManager::hasNamedRoom(message.roomId))
    {
        // the "[path] " prefix, except for a room whose short path holds "named."
        Unicode::String prefix;
        roomPrefix(*node, prefix);
        if (Unicode::wideToNarrow(prefix).find("named.") == std::string::npos)
            roomPrefix(*node, text);
    }
    static const Unicode::String s_separator = Unicode::narrowToWide("\\>032: ");     // built on first use
    text += CuiChatManager::getShortName(message.from.chatId);
    text += s_separator;
    Unicode::String body = message.message;                                            // +0x38
    ProsePackageManagerClient::appendAllProsePackages(message.outOfBand, body, -1, -1);
    const bool filtered = CuiChatHost::get().isProfanityFiltered();
    const uint32_t planetRoomId = CuiChatRoomManager::getPlanetRoomId();
    const uint32_t groupRoomId = CuiChatRoomManager::getGroupRoomId();
    const uint32_t guildRoomId = CuiChatRoomManager::getGuildRoomId();
    if (message.roomId == groupRoomId)
        text += ClientTextManager::colorAndFilterText(body, ClientTextManager::TT_chatChannelGroup, filtered);   // 0x10
    else if (message.roomId == guildRoomId)
        text += ClientTextManager::colorAndFilterText(body, ClientTextManager::TT_guild, filtered);              // 0xd
    else
        text += ClientTextManager::colorAndFilterText(body, ClientTextManager::TT_chatChannel, filtered);        // 0xf
    text += Unicode::narrowToWide("\\>000");
    SwgCuiChatWindow &core = window.getCore();
    if (message.roomId == planetRoomId)
        core.appendTextToChannel(ChannelId(SwgCuiChatWindow::CT_planet), text, false);
    else if (message.roomId == groupRoomId)
        core.appendTextToChannel(ChannelId(SwgCuiChatWindow::CT_group), text, false);
    else if (message.roomId == guildRoomId)
        core.appendTextToChannel(ChannelId(SwgCuiChatWindow::CT_guild), text, false);
    else if (CuiChatRoomManager::hasNamedRoom(message.roomId))
        core.appendTextToChannel(ChannelId(SwgCuiChatWindow::CT_named, node->getFullPath()), text, false);
    else
        core.appendTextToChannel(ChannelId(SwgCuiChatWindow::CT_chatRoom, node->getFullPath()), text, false);
}

// the room's channel (public: the room type +0x10 is 0) gets an empty line, which creates a tab for it when no tab shows it; a tab whose default channel is the
// room without a display name takes the channel again (its display name); "[path] self_join" goes to the default channel
void SwgCuiChatWindowRoomCallbacks::onSelfEnteredNoEditor(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node)
{
    const bool isPublic = node.data.flags == 0;                                        // node +0x10
    const ChannelId channel(SwgCuiChatWindow::CT_chatRoom, node.getFullPath(), isPublic);
    SwgCuiChatWindow &core = window.getCore();
    core.appendTextToChannel(channel, Unicode::String(), true);
    Unicode::String text;
    roomPrefix(node, text);
    text += localize(selfJoin());
    for (int i = 0; i < core.getTabCount(); ++i)
    {
        Tab *const tab = core.getTab(i);
        if (tab->getDefaultChannel() == channel && tab->getDefaultChannel().getDisplayName().empty())   // +0x14 / +0x18 equal, +0x30 == +0x34
            tab->setDefaultChannel(channel);
    }
    core.appendTextToDefaultChannel(text);
}

void SwgCuiChatWindowRoomCallbacks::onSelfEntered(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node)
{
    if (SwgCuiChatWindowTabEditor *const editor = findTabEditor(window))
        if (editor->handleChatRoomJoin(node))
            return;
    onSelfEnteredNoEditor(window, node);
}

// only a private room (+0x10 != 0) announces the avatar
void SwgCuiChatWindowRoomCallbacks::onOtherEntered(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node, const ChatAvatarId &avatar)
{
    if (node.data.flags == 0)
        return;
    Unicode::String text;
    roomPrefix(node, text);
    text += CuiChatManager::prosify(avatar, otherEnteredProse());
    window.getCore().appendTextToChannel(ChannelId(SwgCuiChatWindow::CT_chatRoom, node.getFullPath()), text, false);
}

void SwgCuiChatWindowRoomCallbacks::onModeratorAdded(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node, const ChatAvatarId &avatar)
{
    const ChatAvatarId self = CuiChatManager::getSelfAvatarId();
    Unicode::String text;
    roomPrefix(node, text);
    if (!CuiChatRoomAvatar::equals(self, avatar))
        text += CuiChatManager::prosify(avatar, otherModeratorAddedProse());
    else
        text += localize(selfModeratorAdded());
    window.getCore().appendTextToChannel(ChannelId(SwgCuiChatWindow::CT_chatRoom, node.getFullPath()), text, false);
}

void SwgCuiChatWindowRoomCallbacks::onModeratorRemoved(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node, const ChatAvatarId &avatar)
{
    const ChatAvatarId self = CuiChatManager::getSelfAvatarId();
    Unicode::String text;
    roomPrefix(node, text);
    if (!CuiChatRoomAvatar::equals(self, avatar))
        text += CuiChatManager::prosify(avatar, otherModeratorRemovedProse());
    else
        text += localize(selfModeratorRemoved());
    window.getCore().appendTextToChannel(ChannelId(SwgCuiChatWindow::CT_chatRoom, node.getFullPath()), text, false);
}

void SwgCuiChatWindowRoomCallbacks::removeRoomChannel(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node, bool announce)
{
    const ChannelId channel(SwgCuiChatWindow::CT_chatRoom, node.getFullPath());
    SwgCuiChatWindow &core = window.getCore();
    if (announce)
    {
        Unicode::String text;
        roomPrefix(node, text);
        text += localize(selfLeft());
        core.appendTextToChannel(channel, text, false);
    }
    for (int i = 0; i < core.getTabCount(); ++i)
        core.getTab(i)->removeChannel(channel);
}

void SwgCuiChatWindowRoomCallbacks::onSelfLeft(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node)
{
    onSelfLeftWithTabEditor(window, node, true);
}

void SwgCuiChatWindowRoomCallbacks::onSelfLeftWithTabEditor(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node, bool announce)
{
    if (SwgCuiChatWindowTabEditor *const editor = findTabEditor(window))
        editor->handleChatRoomLeave(node);
    removeRoomChannel(window, node, announce);
}

// only a private room (+0x10 != 0) announces the avatar
void SwgCuiChatWindowRoomCallbacks::onOtherLeft(SwgCuiChatWindowMediator &window, const CuiChatRoomDataNode &node, const ChatAvatarId &avatar)
{
    if (node.data.flags == 0)
        return;
    Unicode::String text;
    roomPrefix(node, text);
    text += CuiChatManager::prosify(avatar, otherLeftProse());
    window.getCore().appendTextToChannel(ChannelId(SwgCuiChatWindow::CT_chatRoom, node.getFullPath()), text, false);
}
