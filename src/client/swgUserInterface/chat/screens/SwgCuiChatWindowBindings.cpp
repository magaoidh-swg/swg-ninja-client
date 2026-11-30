// SwgCuiChatWindowBindings.cpp -- see SwgCuiChatWindowBindings.h.
#include "SwgCuiChatWindowBindings.h"

#include "CommunityManager.h"
#include "ConfigClientGame.h"
#include "CuiChatRoomDataNode.h"
#include "CuiChatRoomManager.h"
#include "CuiCommandTableParser.h"
#include "CuiDragInfo.h"
#include "CuiInstantMessageManager.h"
#include "CuiPersistentMessageManager.h"
#include "CuiWorkspace.h"
#include "Game.h"
#include "MatchMakingManager.h"
#include "Object.h"
#include "PlayerObject.h"
#include "SwgCuiChatMessages.h"
#include "SwgCuiChatRoomsHost.h"
#include "SwgCuiChatWindowMediator.h"
#include "SwgCuiChatWindowRoomCallbacks.h"
#include "SwgCuiChatWindowTabEditor.h"
#include "SwgCuiCommandParserChatRoom.h"
#include "SwgCuiCommunityMessages.h"
#include "SwgCuiHudServices.h"
#include "Transceiver.h"
#include "UIPage.h"
#include "WhoManager.h"

#include <memory>
#include <typeinfo>

namespace
{
    typedef CuiChatRoomManager::Messages RoomMessages;
    typedef CuiInstantMessageManager::Messages InstantMessages;
    typedef CuiPersistentMessageManager::Messages PersistentMessages;
    typedef MatchMakingManager::Messages MatchMakingMessages;
    typedef CommunityManager::Messages CommunityMessages;

    bool s_installed = false;
    SwgCuiChatWindowMediator::Hooks s_previous;
    CuiCommandTableParser::Host s_previousParserHost;
    void (*s_previousWhoStatusMessage)(const Unicode::String &) = nullptr;
    std::function<bool(const UIWidget &, int &)> s_previousReadChatTabDrag;
    std::function<void(const UIPoint &, int)> s_previousDropChatTab;

    // the receivers of one window (the window's callback list, +0xc8 in the original): each member forwards the payload to the window's receiver
    class WindowReceivers
    {
    public:
        explicit WindowReceivers(SwgCuiChatWindowMediator &window) : m_window(window)
        {
            // the order of the original constructor
            m_callback.connect(*this, &WindowReceivers::onCreateFailed, static_cast<RoomMessages::CreateFailed *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onCreated, static_cast<RoomMessages::Created *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onDestroyed, static_cast<RoomMessages::Destroyed *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onDestroyFailed, static_cast<RoomMessages::DestroyFailed *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onJoinFailed, static_cast<RoomMessages::JoinFailed *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onMessageReceived, static_cast<RoomMessages::MessageReceived *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onOtherEntered, static_cast<RoomMessages::OtherEntered *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onOtherLeft, static_cast<RoomMessages::OtherLeft *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onSelfEntered, static_cast<RoomMessages::SelfEntered *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onSelfLeft, static_cast<RoomMessages::SelfLeft *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onStatusMessage, static_cast<RoomMessages::StatusMessage *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onModeratorAdded, static_cast<RoomMessages::ModeratorAdded *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onModeratorRemoved, static_cast<RoomMessages::ModeratorRemoved *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onInstantMessageFailed, static_cast<InstantMessages::MessageFailed *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onInstantMessageReceived, static_cast<InstantMessages::MessageReceived *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onPlanetRoomIdChanged, static_cast<RoomMessages::PlanetRoomIdChanged *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onGroupRoomIdChanged, static_cast<RoomMessages::GroupRoomIdChanged *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onGuildRoomIdChanged, static_cast<RoomMessages::GuildRoomIdChanged *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onNamedRoomIdChanged, static_cast<RoomMessages::NamedRoomIdChanged *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onHeaderReceived, static_cast<PersistentMessages::HeaderReceived *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onTabChangeCompleted,
                static_cast<SwgCuiChatWindowTabEditor::Messages::ChangeCompleted *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onMatchFoundResultString, static_cast<MatchMakingMessages::MatchFoundResultString *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onQuickMatchFoundResultString, static_cast<MatchMakingMessages::QuickMatchFoundResultString *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onCharacterMatchRetrieved,
                static_cast<SwgCuiCommunityMessages::CharacterMatchRetrieved *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onShowFriendList, static_cast<CommunityMessages::ShowFriendListMessage *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onShowIgnoreList, static_cast<CommunityMessages::ShowIgnoreListMessage *>(nullptr));
            m_callback.connect(*this, &WindowReceivers::onFriendOnlineStatusChanged, static_cast<CommunityMessages::FriendOnlineStatusChanged *>(nullptr));
        }

        void onCreateFailed(const Unicode::String &text) { m_window.getCore().onChatRoomCreateFailed(text); }
        void onCreated(const CuiChatRoomDataNode &node) { SwgCuiChatWindowRoomCallbacks::onCreated(m_window, node); }
        void onDestroyed(const RoomMessages::RoomAvatarPair &payload)
        {
            if (payload.first && payload.second)
                SwgCuiChatWindowRoomCallbacks::onDestroyed(m_window, *payload.first, payload.second->chatId);
        }
        void onDestroyFailed(const RoomMessages::RoomStringPair &payload) { m_window.getCore().onChatRoomDestroyFailed(payload.second); }   // payload + 4
        void onJoinFailed(const Unicode::String &text) { m_window.getCore().onChatRoomJoinFailed(text); }
        void onMessageReceived(const CuiChatRoomMessage &message) { SwgCuiChatWindowRoomCallbacks::onMessageReceived(m_window, message); }
        void onOtherEntered(const RoomMessages::RoomAvatarPair &payload)
        {
            if (payload.first && payload.second)
                SwgCuiChatWindowRoomCallbacks::onOtherEntered(m_window, *payload.first, payload.second->chatId);
        }
        void onOtherLeft(const RoomMessages::RoomAvatarPair &payload)
        {
            if (payload.first && payload.second)
                SwgCuiChatWindowRoomCallbacks::onOtherLeft(m_window, *payload.first, payload.second->chatId);
        }
        void onSelfEntered(const CuiChatRoomDataNode &node) { SwgCuiChatWindowRoomCallbacks::onSelfEntered(m_window, node); }
        void onSelfLeft(const CuiChatRoomDataNode &node) { SwgCuiChatWindowRoomCallbacks::onSelfLeft(m_window, node); }
        void onStatusMessage(const CuiChatRoomManagerStatusMessage &message) { m_window.getCore().onChatRoomStatusMessage(message.text); }   // + 8
        void onModeratorAdded(const RoomMessages::RoomAvatarPair &payload)
        {
            if (payload.first && payload.second)
                SwgCuiChatWindowRoomCallbacks::onModeratorAdded(m_window, *payload.first, payload.second->chatId);
        }
        void onModeratorRemoved(const RoomMessages::RoomAvatarPair &payload)
        {
            if (payload.first && payload.second)
                SwgCuiChatWindowRoomCallbacks::onModeratorRemoved(m_window, *payload.first, payload.second->chatId);
        }
        void onInstantMessageFailed(const Unicode::String &text) { m_window.getCore().onInstantMessageFailed(text); }
        void onInstantMessageReceived(const CuiInstantMessageManagerElement &element) { m_window.getCore().onInstantMessageReceived(element.avatarId, element.message); }
        void onPlanetRoomIdChanged(const uint32_t &) { SwgCuiChatWindowRoomCallbacks::onPlanetRoomIdChanged(m_window); }
        void onGroupRoomIdChanged(const uint32_t &) { SwgCuiChatWindowRoomCallbacks::onGroupRoomIdChanged(m_window); }
        void onGuildRoomIdChanged(const uint32_t &) { SwgCuiChatWindowRoomCallbacks::onGuildRoomIdChanged(m_window); }
        void onNamedRoomIdChanged(const uint32_t &roomId) { SwgCuiChatWindowRoomCallbacks::onNamedRoomIdChanged(m_window, roomId); }
        void onHeaderReceived(const CuiPersistentMessageManager::Data &data) { m_window.getCore().onPersistentMessageHeaderReceived(static_cast<char>(data.status)); }
        void onTabChangeCompleted(const SwgCuiChatWindow::Tab &tab) { m_window.onTabEditorChangeCompleted(tab); }
        void onMatchFoundResultString(const Unicode::String &text) { m_window.getCore().onMatchFoundResultString(text); }
        void onQuickMatchFoundResultString(const Unicode::String &text) { m_window.getCore().onQuickMatchFoundResultString(text); }
        void onCharacterMatchRetrieved(const SwgCuiCommunityMessages::CharacterMatchResults &results)
        {
            std::vector<Unicode::String> lines;
            if (!results.empty())
                WhoManager::buildResultStrings(results, lines);
            m_window.getCore().onCharacterMatchRetrieved(lines, results.size(), WhoManager::s_maximumResults);
        }
        void onShowFriendList(const bool &) { m_window.getCore().onShowFriendListMessage(); }
        void onShowIgnoreList(const bool &) { m_window.getCore().onShowIgnoreListMessage(); }
        void onFriendOnlineStatusChanged(const Unicode::String &name) { m_window.getCore().onFriendOnlineStatusChanged(name); }

    private:
        WindowReceivers(const WindowReceivers &);
        WindowReceivers &operator=(const WindowReceivers &);

        SwgCuiChatWindowMediator &m_window;
        MessageDispatch::Callback m_callback;
    };

    std::shared_ptr<void> connectWindowCallbacks(SwgCuiChatWindowMediator &window)
    {
        return std::shared_ptr<void>(new WindowReceivers(window), [](void *p) { delete static_cast<WindowReceivers *>(p); });
    }

    // the editor part
    void openTabEditor(SwgCuiChatWindowMediator &window, const SwgCuiChatWindow::Tab &tab)
    {
        CuiWorkspaceHost *const workspace = window.getContainingWorkspace();
        if (!workspace)
            return;
        SwgCuiChatWindowTabEditor *editor = dynamic_cast<SwgCuiChatWindowTabEditor *>(workspace->findMediatorByType(typeid(SwgCuiChatWindowTabEditor)));
        if (!editor)
        {
            editor = SwgCuiChatWindowTabEditor::createInto(workspace->getPage());
            if (!editor)
                return;
            editor->setSettingsAutoSizeLocation(true, true);
            workspace->addMediator(*editor);
        }
        editor->activate();
        workspace->focusMediator(*editor, true);
        editor->setTab(tab);
    }

    // reads the CuiDragInfo of a dragged widget
    void readDragInfo(const UIWidget &dragged, int &type, std::string &cmdStr, float &value, bool &valueValid)
    {
        const CuiDragInfo info(dragged);
        type = static_cast<int>(info.type);
        cmdStr = info.str;                                                             // "CmdStr"
        value = info.commandValue;
        valueValid = info.commandValueValid;
    }
}

void SwgCuiChatWindowBindings::install()
{
    if (s_installed)
        return;
    s_installed = true;

    SwgCuiChatWindowMediator::Hooks &hooks = SwgCuiChatWindowMediator::hooks();
    s_previous = hooks;
    hooks.connectWindowCallbacks = &connectWindowCallbacks;
    hooks.findChatRoomId = [](const std::string &name, uint32_t &roomId) {
        const CuiChatRoomDataNode *const node = CuiChatRoomManager::findRoomNode(name);
        if (!node)
            return false;
        roomId = node->data.roomId;
        return true;
    };
    hooks.getPlanetRoomId = []() { return CuiChatRoomManager::getPlanetRoomId(); };
    hooks.getGroupRoomId = []() { return CuiChatRoomManager::getGroupRoomId(); };
    hooks.getGuildRoomId = []() { return CuiChatRoomManager::getGuildRoomId(); };
    hooks.setChatRoomParserRoom = [](uint32_t roomId) { SwgCuiCommandParserChatRoom::setCurrentChatRoom(roomId); };
    hooks.openTabEditor = &openTabEditor;
    hooks.readDragInfo = &readDragInfo;
    hooks.performAction = [](const std::string &action, const Unicode::String &params) { SwgCuiChatRoomsHost::get().performAction(action, params); };
    if (!hooks.createAuxParser)
        hooks.createAuxParser = []() -> CommandParser * { return new CuiCommandTableParser; };

    // the chat tab branch of the HUD's world drop
    SwgCuiHudServices::Services &hud = SwgCuiHudServices::services();
    s_previousReadChatTabDrag = hud.readChatTabDrag;
    s_previousDropChatTab = hud.dropChatTabIntoWorld;
    hud.readChatTabDrag = [](const UIWidget &dragObject, int &tabId) {
        const CuiDragInfo info(dragObject);
        if (info.type != CuiDragInfoTypes::CDIT_command && info.type != CuiDragInfoTypes::CDIT_macro)    // 2 / 4
            return false;
        if (!info.commandValueValid)
            return false;
        static const std::string prefix("/ui action chatTab ");
        if (info.str.compare(0, prefix.size(), prefix) != 0)
            return false;
        tabId = static_cast<int>(info.commandValue);                                   // truncated
        return true;
    };
    hud.dropChatTabIntoWorld = [](const UIPoint &dropPoint, int tabId) { SwgCuiChatWindowMediator::dropTabIntoWorld(dropPoint, tabId); };

    CuiCommandTableParser::Host &parserHost = CuiCommandTableParser::host();
    s_previousParserHost = parserHost;
    parserHost.getPlayer = []() -> const Object * { return Game::isInstalled() ? Game::getPlayer() : nullptr; };
    parserHost.getPlayerObject = []() -> const PlayerObject * { return Game::isInstalled() ? Game::getPlayerObject() : nullptr; };
    parserHost.getCsrCommandsEnabled = []() { return ConfigClientGame::getAdminEnabled(); };

    // PlayerObject's match making callback emits PlayerObject::Messages::WhoStatusMessage for every changed bit; every chat window's core receives it
    s_previousWhoStatusMessage = PlayerObject::hooks().whoStatusMessage;
    PlayerObject::hooks().whoStatusMessage = &SwgCuiChatMessages::emitWhoStatusMessage;
}

void SwgCuiChatWindowBindings::remove()
{
    if (!s_installed)
        return;
    s_installed = false;
    SwgCuiChatWindowMediator::Hooks &hooks = SwgCuiChatWindowMediator::hooks();
    hooks.connectWindowCallbacks = s_previous.connectWindowCallbacks;
    hooks.findChatRoomId = s_previous.findChatRoomId;
    hooks.getPlanetRoomId = s_previous.getPlanetRoomId;
    hooks.getGroupRoomId = s_previous.getGroupRoomId;
    hooks.getGuildRoomId = s_previous.getGuildRoomId;
    hooks.setChatRoomParserRoom = s_previous.setChatRoomParserRoom;
    hooks.openTabEditor = s_previous.openTabEditor;
    hooks.readDragInfo = s_previous.readDragInfo;
    hooks.performAction = s_previous.performAction;
    hooks.createAuxParser = s_previous.createAuxParser;
    SwgCuiHudServices::services().readChatTabDrag = s_previousReadChatTabDrag;
    SwgCuiHudServices::services().dropChatTabIntoWorld = s_previousDropChatTab;
    CuiCommandTableParser::host() = s_previousParserHost;
    PlayerObject::hooks().whoStatusMessage = s_previousWhoStatusMessage;
    s_previousWhoStatusMessage = nullptr;
}

bool SwgCuiChatWindowBindings::isInstalled() { return s_installed; }
