// SwgCuiChatWindow.cpp -- the chat text routing core of SwgCuiChatWindow, see SwgCuiChatWindowTypes.h.
#include "SwgCuiChatWindowTypes.h"

#include "ClientTextManager.h"
#include "Colors.h"
#include "CommunityManager.h"
#include "CuiChatExternals.h"
#include "CuiChatHost.h"
#include "CuiChatManager.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "StringId.h"
#include "SwgCuiChatMessages.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <map>

namespace
{
    std::vector<SwgCuiChatWindow *> s_windows[SwgCuiChatWindow::kSceneTypeCount];      // type * 0xc
    std::deque<Unicode::String> s_chatHistory;
    int s_chatHistoryCharacters = 0;
    int s_historySceneType = SwgCuiChatWindow::kHistorySceneType;

    const StringId &imReceivedBriefProse()
    {
        static const StringId id("ui", "im_received_brief_prose");
        return id;
    }
    const StringId &imReceivedProse()
    {
        static const StringId id("ui", "im_received_prose");
        return id;
    }

    // the StringIds of the receivers (the static StringId globals; each table / text read from its initialiser)
    const StringId &pmNewMessageReceived() { static const StringId id("ui_pm", "new_message_received"); return id; }
    const StringId &whoTitle() { static const StringId id("ui_who", "title"); return id; }
    const StringId &whoEmpty() { static const StringId id("ui_who", "empty"); return id; }
    const StringId &whoFoundOne() { static const StringId id("ui_who", "found_one"); return id; }
    const StringId &whoFoundMany() { static const StringId id("ui_who", "found_many"); return id; }
    const StringId &whoFoundTruncated() { static const StringId id("ui_who", "found_truncated"); return id; }
    const StringId &whoFriendTitle() { static const StringId id("ui_who", "friend_title"); return id; }
    const StringId &whoFriendNone() { static const StringId id("ui_who", "friend_none"); return id; }
    const StringId &whoFriendListGroupOther() { static const StringId id("ui_who", "friend_list_group_other"); return id; }
    const StringId &whoFriendOne() { static const StringId id("ui_who", "friend_one"); return id; }
    const StringId &whoFriendMany() { static const StringId id("ui_who", "friend_many"); return id; }
    const StringId &whoFriendHidden() { static const StringId id("ui_who", "friend_hidden"); return id; }
    const StringId &whoIgnoreTitle() { static const StringId id("ui_who", "ignore_title"); return id; }
    const StringId &whoIgnoreNone() { static const StringId id("ui_who", "ignore_none"); return id; }
    const StringId &whoIgnoreOne() { static const StringId id("ui_who", "ignore_one"); return id; }
    const StringId &whoIgnoreMany() { static const StringId id("ui_who", "ignore_many"); return id; }
    const StringId &cmntyFriendOnline() { static const StringId id("ui_cmnty", "friend_online"); return id; }
    const StringId &cmntyFriendOffline() { static const StringId id("ui_cmnty", "friend_offline"); return id; }

    Unicode::String localize(const StringId &id) { return CuiChatHost::get().localize(id); }

    // CuiStringVariablesManager::process(StringId, data, result): the localized text (through the chat host like every localize of this
    // library), then the variable substitution
    Unicode::String processDigit(const StringId &id, int digit)
    {
        CuiStringVariablesData data;
        data.digit_i = digit;                                                           // +0xc
        Unicode::String result;
        CuiStringVariablesManager::process(localize(id), data, result);
        return result;
    }
}

SwgCuiChatWindow::SwgCuiChatWindow(int sceneType, TabPane *pane) : m_pane(pane), m_tabVector(), m_sceneType(sceneType) {}

SwgCuiChatWindow::~SwgCuiChatWindow()
{
    unregisterWindow();
    for (size_t i = 0; i < m_tabVector.size(); ++i)
        delete m_tabVector[i];
}

std::vector<SwgCuiChatWindow *> &SwgCuiChatWindow::getWindows(int sceneType) { return s_windows[sceneType]; }

void SwgCuiChatWindow::registerWindow()
{
    s_windows[m_sceneType].push_back(this);
    if (!m_messageCallback)
    {
        // the constructor's connections of Game::Messages::DebugPrintUi and PlayerObject::Messages::WhoStatusMessage: "listen for any"
        m_messageCallback.reset(new MessageDispatch::Callback);
        m_messageCallback->connect(*this, &SwgCuiChatWindow::onDebugPrintUi, static_cast<SwgCuiChatMessages::DebugPrintUi *>(nullptr));
        m_messageCallback->connect(*this, &SwgCuiChatWindow::onWhoStatusMessage, static_cast<SwgCuiChatMessages::WhoStatusMessage *>(nullptr));
    }
}

void SwgCuiChatWindow::unregisterWindow()
{
    m_messageCallback.reset();
    std::vector<SwgCuiChatWindow *> &list = s_windows[m_sceneType];
    list.erase(std::remove(list.begin(), list.end(), this), list.end());
}

SwgCuiChatWindow::Tab *SwgCuiChatWindow::getTab(int index)
{
    if (index >= 0 && index < static_cast<int>(m_tabVector.size()))
        return m_tabVector[static_cast<size_t>(index)];
    return nullptr;
}

const SwgCuiChatWindow::Tab *SwgCuiChatWindow::getTab(int index) const { return const_cast<SwgCuiChatWindow *>(this)->getTab(index); }

SwgCuiChatWindow::Tab *SwgCuiChatWindow::getActiveTab() { return getTab(m_pane->getActiveTabIndex()); }

void SwgCuiChatWindow::nextTab()
{
    const int index = m_pane->getActiveTabIndex();
    if (index >= 0 && index < m_pane->getTabCount() - 1)
    {
        m_pane->setActiveTab(index + 1);
        return;
    }
    m_pane->setActiveTab(0);
}

void SwgCuiChatWindow::prevTab()
{
    if (m_pane->getTabCount() > 0)
    {
        int index = m_pane->getActiveTabIndex();
        if (index < 1)
            index = m_pane->getTabCount();
        m_pane->setActiveTab(index - 1);
    }
}

void SwgCuiChatWindow::setActiveTab(int index)
{
    const int count = m_pane->getTabCount();
    if (count > 0)
        m_pane->setActiveTab(std::min(std::max(index, 0), count - 1));
}

int SwgCuiChatWindow::findChatTabByTabId(int id) const
{
    for (size_t i = 0; i < m_tabVector.size(); ++i)
        if (m_tabVector[i]->getTabId() == id)
            return static_cast<int>(i);
    return -1;
}

SwgCuiChatWindow::Tab *SwgCuiChatWindow::staticFindChatTabByTabId(int tabId, SwgCuiChatWindow *&chatWindow, int &index)
{
    const std::vector<SwgCuiChatWindow *> &list = s_windows[CuiChatHost::get().isSpaceScene() ? 1 : 0];
    for (size_t i = 0; i < list.size(); ++i)
    {
        const int found = list[i]->findChatTabByTabId(tabId);
        if (found >= 0)
        {
            index = found;
            chatWindow = list[i];
            return list[i]->getTab(found);
        }
    }
    return nullptr;
}

SwgCuiChatWindow::Tab *SwgCuiChatWindow::addTab(const ChannelId &id, const Unicode::String &value)
{
    Tab *const tab = new Tab;
    tab->setDefaultChannel(id);
    if (!value.empty())
        tab->appendText(id, value);
    tab->setUnmodified(true);
    addTab(*tab);
    return tab;
}

void SwgCuiChatWindow::addTab(Tab &tab)
{
    m_tabVector.push_back(&tab);
    m_pane->tabAdded(tab);
}

// every tab that shows the channel (every tab for the channel "none") gets the text; the channel is created when no tab shows it and `create` is set
void SwgCuiChatWindow::appendTextToChannel(const ChannelId &id, const Unicode::String &str, bool create)
{
    bool appended = false;
    for (size_t i = 0; i < m_tabVector.size(); ++i)
    {
        Tab *const tab = m_tabVector[i];
        if (id.type == CT_none || tab->hasChannel(id))
        {
            tab->appendText(id, str);
            appended = true;
        }
    }

    if (!appended && create)
        addTab(id, str);

    if (id == ChannelId(CT_spatial) && m_sceneType == s_historySceneType)
        pushChatHistory(str);
}

// Game's chat output (sent it to every registered window by hand; it IS the DebugPrintUi message every window's receiver listens to, so it is
// emitted -- the windows of both scene types get it, each appends it to its current tab, see SwgCuiChatMessages.h)
void SwgCuiChatWindow::printPrelocalizedChat(const Unicode::String &text)
{
    SwgCuiChatMessages::emitDebugPrintUi(text);
}

// the text goes to the active tab of this window (and of the root window of the scene type, when this is not the root and the root has tabs)
void SwgCuiChatWindow::appendTextToCurrentTab(const Unicode::String &str)
{
    const std::vector<SwgCuiChatWindow *> &list = s_windows[m_sceneType];
    SwgCuiChatWindow *const root = list.empty() ? nullptr : list.front();
    if (root && (this == root || root->m_tabVector.empty()))
    {
        const int index = m_pane->getActiveTabIndex();
        if (index >= 0 && index < static_cast<int>(m_tabVector.size()))
        {
            Tab *const tab = m_tabVector[static_cast<size_t>(index)];
            if (tab)
                tab->appendText(ChannelId(CT_none), str);
        }
    }
}

void SwgCuiChatWindow::appendTextToDefaultChannel(const Unicode::String &str) { appendTextToChannel(ChannelId(), str, false); }

void SwgCuiChatWindow::onSpatialChatReceived(const Unicode::String &str) { appendTextToChannel(ChannelId(CT_spatial), str, false); }

void SwgCuiChatWindow::onSystemMessageReceived(const SystemMessage &msg)
{
    const bool filtered = CuiChatHost::get().isProfanityFiltered();
    if ((msg.flags & 4) == 0)
        appendTextToChannel(ChannelId(CT_systemMessage), ClientTextManager::colorAndFilterText(msg.text, ClientTextManager::TT_systemMessage, filtered), false);
    else
        appendTextToChannel(ChannelId(CT_quest), ClientTextManager::colorAndFilterText(msg.text, ClientTextManager::TT_systemMessage, filtered), false);
}

void SwgCuiChatWindow::onCombatSpamReceived(const std::pair<Unicode::String, int> &payload)
{
    appendTextToChannel(ChannelId(CT_combat), ClientTextManager::colorAndFilterText(payload.first, static_cast<ClientTextManager::TextType>(payload.second), false), false);
}

void SwgCuiChatWindow::onSocialReceived(const Unicode::String &str)
{
    appendTextToChannel(ChannelId(CT_spatial), ClientTextManager::colorAndFilterText(str, ClientTextManager::TT_social, false), false);
}

// "<name> tells you, '<text>'" in the brief or the prose form
void SwgCuiChatWindow::onPmReceived(const PersistentMessage &data)
{
    onInstantMessageReceived(data.fromCharacterName, data.message);
}

// the element's +0 avatar and +0x24 text
void SwgCuiChatWindow::onInstantMessageReceived(const ChatAvatarId &from, const Unicode::String &message)
{
    const bool filtered = CuiChatHost::get().isProfanityFiltered();
    const Unicode::String text = ClientTextManager::colorAndFilterText(message, ClientTextManager::TT_tell, filtered);
    const StringId &id = CuiChatManager::getChatStyle() == 0 ? imReceivedBriefProse() : imReceivedProse();
    appendTextToChannel(ChannelId(CT_instantMessage), CuiChatManager::prosify(from, text, id), false);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the receivers of the message callbacks of the constructor

// the text (+8) of the status message
void SwgCuiChatWindow::onChatRoomStatusMessage(const Unicode::String &text) { appendTextToDefaultChannel(text); }

void SwgCuiChatWindow::onDebugPrintUi(const Unicode::String &text) { appendTextToCurrentTab(text); }

void SwgCuiChatWindow::onInstantMessageFailed(const Unicode::String &text) { appendTextToDefaultChannel(text); }

// only a header whose status byte (+0x50) is 'N' (a new message) is announced
void SwgCuiChatWindow::onPersistentMessageHeaderReceived(char status)
{
    if (status == 'N')
        appendTextToDefaultChannel(localize(pmNewMessageReceived()));
}

void SwgCuiChatWindow::onChatRoomCreateFailed(const Unicode::String &text) { appendTextToDefaultChannel(text); }
void SwgCuiChatWindow::onChatRoomJoinFailed(const Unicode::String &text) { appendTextToDefaultChannel(text); }
void SwgCuiChatWindow::onChatRoomDestroyFailed(const Unicode::String &text) { appendTextToDefaultChannel(text); }

// the match making channel (8), the text coloured as match making (0xc), filtered when the game filters profanity
void SwgCuiChatWindow::onMatchFoundResultString(const Unicode::String &text)
{
    const bool filtered = CuiChatHost::get().isProfanityFiltered();
    appendTextToChannel(ChannelId(CT_matchMaking), ClientTextManager::colorAndFilterText(text, ClientTextManager::TT_matchMaking, filtered), false);
}

void SwgCuiChatWindow::onQuickMatchFoundResultString(const Unicode::String &text) { onMatchFoundResultString(text); }

// ClientTextManager::colorText (type 0xb) into the current tab
void SwgCuiChatWindow::onWhoStatusMessage(const Unicode::String &text)
{
    appendTextToCurrentTab(ClientTextManager::colorText(text, ClientTextManager::TT_systemMessage));
}

// every line goes to the current tab; the title / count lines start with the colour code of PackedRgb::solidWhite
void SwgCuiChatWindow::onCharacterMatchRetrieved(const std::vector<Unicode::String> &lines, size_t resultCount, int maximumResults)
{
    const Unicode::String prefix = ClientTextManager::getColorCode(PackedRgb::solidWhite);
    if (resultCount == 0)
    {
        appendTextToCurrentTab(prefix + localize(whoTitle()));
        appendTextToCurrentTab(prefix + localize(whoEmpty()));
        return;
    }
    appendTextToCurrentTab(prefix + localize(whoTitle()));
    for (size_t i = 0; i < lines.size(); ++i)                                           // WhoManager::buildResultStrings
        appendTextToCurrentTab(lines[i]);
    if (lines.size() < 2)
        appendTextToCurrentTab(prefix + localize(whoFoundOne()));
    else
        appendTextToCurrentTab(prefix + processDigit(whoFoundMany(), static_cast<int>(lines.size())));
    if (maximumResults < static_cast<int>(resultCount))                                 // results are 0x50 bytes each
        appendTextToCurrentTab(prefix + localize(whoFoundTruncated()));
}

// the friends grouped by their group name (no group: "friend_list_group_other"), sorted by the lower case name inside a group; a friend that does not
// want its status shown, or an offline friend while offline friends are hidden, only counts as hidden
void SwgCuiChatWindow::onShowFriendListMessage()
{
    const CommunityManager::FriendList &friends = CommunityManager::getFriendList();
    if (friends.empty())
    {
        appendTextToCurrentTab(localize(whoFriendTitle()));
        appendTextToCurrentTab(localize(whoFriendNone()));
        return;
    }
    appendTextToCurrentTab(localize(whoFriendTitle()));

    // the local map<group, map<lower name, FriendData> >
    typedef std::map<Unicode::String, CommunityManager::FriendData> GroupMap;
    std::map<Unicode::String, GroupMap> groups;
    int hidden = 0;
    for (CommunityManager::FriendList::const_iterator it = friends.begin(); it != friends.end(); ++it)
    {
        const CommunityManager::FriendData &friendData = it->second;                    // node + 0x1c
        if (!friendData.isNotifyOnlineStatus() || (CommunityManager::isHideOfflineFriends() && !friendData.isOnline()))
        {
            ++hidden;
            continue;
        }
        const Unicode::String group = friendData.getGroup().empty() ? localize(whoFriendListGroupOther()) : friendData.getGroup();
        // insert only adds a friend the group does not hold yet (the pair insert)
        groups[group].insert(GroupMap::value_type(Unicode::toLower(friendData.getName()), friendData));
    }

    for (std::map<Unicode::String, GroupMap>::const_iterator g = groups.begin(); g != groups.end(); ++g)
    {
        // the group line: the colour of PackedRgb::solidGreen, the group, the reset code
        appendTextToCurrentTab(ClientTextManager::getColorCode(PackedRgb::solidGreen) + g->first + ClientTextManager::getResetTagCode());
        for (GroupMap::const_iterator f = g->second.begin(); f != g->second.end(); ++f)
        {
            // five spaces: four inline push_back(' ') and append(1, ' ')
            Unicode::String line(5, static_cast<Unicode::unicode_char_t>(' '));
            if (f->second.isOnline())                                                  // an online friend in the online status colour
                line += ClientTextManager::getColorCode(ClientTextManager::TT_onlineStatus) + f->second.getName() + ClientTextManager::getResetTagCode();
            else
                line += f->second.getName();
            appendTextToCurrentTab(line);
        }
    }

    Unicode::String summary = friends.size() == 1 ? localize(whoFriendOne()) : processDigit(whoFriendMany(), static_cast<int>(friends.size()));
    summary.append(2, static_cast<Unicode::unicode_char_t>(' '));                      // twice
    summary += processDigit(whoFriendHidden(), hidden);
    appendTextToCurrentTab(summary);
}

// the ignored names (the values of the ignore map) after the title, then the count line
void SwgCuiChatWindow::onShowIgnoreListMessage()
{
    const CommunityManager::IgnoreList &ignored = CommunityManager::getIgnoreList();
    if (ignored.empty())
    {
        appendTextToCurrentTab(localize(whoIgnoreTitle()));
        appendTextToCurrentTab(localize(whoIgnoreNone()));
        return;
    }
    appendTextToCurrentTab(localize(whoIgnoreTitle()));
    for (CommunityManager::IgnoreList::const_iterator it = ignored.begin(); it != ignored.end(); ++it)
        appendTextToCurrentTab(it->second);                                             // node + 0x1c
    if (ignored.size() == 1)
        appendTextToCurrentTab(localize(whoIgnoreOne()));
    else
        appendTextToCurrentTab(processDigit(whoIgnoreMany(), static_cast<int>(ignored.size())));
}

// "<name> [<group>] is online / offline", coloured as an online status line (0x12, unfiltered), into the current tab.  The original also formats the
// current date (CuiUtils::GetSystemSeconds / FormatDate) into a string it never reads; that has no effect and is not repeated here.
void SwgCuiChatWindow::onFriendOnlineStatusChanged(const Unicode::String &name)
{
    CuiStringVariablesData data;
    Unicode::String group;
    data.sourceName = name;                                                             // +0x14
    if (CommunityManager::getFriendGroup(name, group))
    {
        data.sourceName.push_back(static_cast<Unicode::unicode_char_t>(' '));
        data.sourceName += group;
    }
    const StringId &id = CommunityManager::isFriendOnline(name) ? cmntyFriendOnline() : cmntyFriendOffline();
    Unicode::String text;
    CuiStringVariablesManager::process(localize(id), data, text);
    appendTextToCurrentTab(ClientTextManager::colorAndFilterText(text, ClientTextManager::TT_onlineStatus, false));
}

// the vector part: the tab is erased from the vector; the pane drops its data object
SwgCuiChatWindow::Tab *SwgCuiChatWindow::takeTab(int index)
{
    Tab *const tab = getTab(index);
    if (!tab)
        return nullptr;
    m_tabVector.erase(std::remove(m_tabVector.begin(), m_tabVector.end(), tab), m_tabVector.end());
    m_pane->tabRemoved(*tab, index);
    return tab;
}

// the text (ignored when empty) joins the history; older entries leave it while it holds more than 0x4000 characters
void SwgCuiChatWindow::pushChatHistory(const Unicode::String &str)
{
    if (str.empty())
        return;

    while (s_chatHistoryCharacters > 0x4000 && !s_chatHistory.empty())
    {
        s_chatHistoryCharacters -= static_cast<int>(s_chatHistory.front().size());
        s_chatHistory.pop_front();
    }

    s_chatHistoryCharacters = std::max(s_chatHistoryCharacters, 0) + static_cast<int>(str.size());
    s_chatHistory.push_back(str);
}

const std::deque<Unicode::String> &SwgCuiChatWindow::getChatHistory() { return s_chatHistory; }
int SwgCuiChatWindow::getChatHistoryCharacterCount() { return s_chatHistoryCharacters; }

void SwgCuiChatWindow::clearChatHistory()
{
    s_chatHistory.clear();
    s_chatHistoryCharacters = 0;
}

void SwgCuiChatWindow::replayChatHistory(SwgCuiChatWindow *window)
{
    if (!window || s_historySceneType == window->m_sceneType)
        return;
    // the window's spatial channel gets every non empty entry; its scene type is not the history's yet, so nothing is pushed back
    const std::deque<Unicode::String> history = s_chatHistory;
    for (std::deque<Unicode::String>::const_iterator it = history.begin(); it != history.end(); ++it)
        if (!it->empty())
            window->onSpatialChatReceived(*it);
    s_historySceneType = window->m_sceneType;
    clearChatHistory();
}

int SwgCuiChatWindow::getHistorySceneType() { return s_historySceneType; }
void SwgCuiChatWindow::setHistorySceneTypeForTest(int sceneType) { s_historySceneType = sceneType; }
