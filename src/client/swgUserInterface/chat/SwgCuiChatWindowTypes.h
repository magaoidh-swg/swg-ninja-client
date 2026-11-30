// SwgCuiChatWindowTypes.h -- the types the chat window is built from: the channel type enumeration, SwgCuiChatWindow::ChannelId (a chat channel a tab shows)
// and SwgCuiChatWindow::Tab (the text, channels and name of one tab of the chat window).  The window class itself (SwgCuiChatWindow.h) includes this header.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SWGCUICHATWINDOWTYPES_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SWGCUICHATWINDOWTYPES_H

#include "CuiChatTypes.h"
#include "GameMessageTypes.h"
#include "UINotification.h"
#include "Unicode.h"

#include <cstdint>
#include <deque>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace MessageDispatch { class Callback; }

class SwgCuiChatWindow
{
public:
    enum ChannelType
    {
        CT_none = 0,
        CT_chatRoom = 1,
        CT_spatial = 2,
        CT_planet = 3,
        CT_combat = 4,
        CT_systemMessage = 5,
        CT_instantMessage = 6,
        CT_group = 7,
        CT_matchMaking = 8,
        CT_guild = 9,
        CT_named = 10,            // the separator between the predefined channels and the named chat rooms the character has entered
        CT_quest = 11,
        CT_numTypes = 12
    };

    struct ChannelId
    {
        ChannelType type;

        bool operator<(const ChannelId &rhs) const;
        bool operator==(const ChannelId &rhs) const { return type == rhs.type && lowerName == rhs.lowerName; }
        bool operator!=(const ChannelId &rhs) const { return !(*this == rhs); }

        ChannelId();
        explicit ChannelId(ChannelType type_);
        ChannelId(ChannelType type_, const std::string &name_);
        ChannelId(ChannelType type_, const std::string &name_, bool isPublic_);

        void setName(const std::string &name_);
        bool getIsPublic() const { return isPublic; }
        const std::string &getName() const { return name; }
        const Unicode::String &getDisplayName() const { return displayName; }
        const std::string &getLowerName() const { return lowerName; }

        void updateDefaultName();
        void updateDisplayName();

    private:
        std::string lowerName;
        std::string name;               // only valid for the chat room types
        Unicode::String displayName;
        bool isPublic;
    };

    class Tab : public UINotificationServer
    {
    public:
        typedef std::vector<ChannelId> ChannelVector;
        typedef std::set<ChannelId> ChannelSet;

        Tab();
        Tab(const Tab &rhs);
        virtual ~Tab();
        Tab &operator=(const Tab &rhs);
        Tab &copy(const Tab &rhs, bool copyText);

        bool hasChannel(const ChannelId &id) const;
        const ChannelId &getDefaultChannel() const { return m_defaultChannel; }
        void addChannel(const ChannelId &id);
        void removeChannel(const ChannelId &id);
        void setDefaultChannel(const ChannelId &id);
        void getChannels(ChannelVector &cv) const;
        bool channelsEmpty() const;

        void appendText(const ChannelId &id, const Unicode::String &str);
        void getAppendableText(const Unicode::String &current, Unicode::String &str) const;
        int getLineCount() const;
        int removeLeadingLines(int num);

        const Unicode::String &getText() const { return m_text; }
        const Unicode::String &getName() const { return m_name; }
        const Unicode::String &getUserAssignedName() const { return m_userAssignedName; }
        void setUserAssignedName(const Unicode::String &str);

        void mergeTab(const Tab &rhs);
        void setModified(const ChannelId &id, bool b, bool notify = true);
        void setUnmodified(bool notify = true);
        bool isModified(const ChannelId &id) const;
        bool updateModifiedDifference(const Tab &rhs, bool notify = true);

        int getTabId() const { return m_tabId; }
        void setTabId(int id);
        static void setLastTabId(int id);
        static int getLastTabId();
        int getCharactersCut() const { return m_charactersCut; }
        void clearCharactersCut();
        bool hasUserAssignedName() const { return m_hasUserAssignedName; }

        void saveTabSettings(const std::string &mediatorName, int index) const;
        void loadTabSettings(const std::string &mediatorName, int index);

        // test support
        const ChannelSet &getChannelSet() const { return *m_channels; }
        const ChannelSet &getModifiedChannelSet() const { return *m_modifiedChannels; }

    private:
        void updateName(bool notify);

        ChannelId m_defaultChannel;
        ChannelSet *m_channels;
        ChannelSet *m_modifiedChannels;
        Unicode::String m_text;
        Unicode::String m_name;
        Unicode::String m_userAssignedName;
        bool m_hasUserAssignedName;
        bool m_modified;
        int m_tabId;
        int m_charactersCut;
    };

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // The window itself.  The 2005 class derives from CuiMediator, UIEventCallback, UINotification and MessageDispatch::Receiver (object size 0xe8, vtable)
    // this class is the part that routes chat text into the tabs and does not touch a widget: the tab list, the active tab, the channel routing
    // (appendTextToChannel and its callers) and the receivers of spatial chat, system messages, combat spam, socials, tells, the instant / persistent message events,
    // the who / friend / ignore lists and the match making strings.  The widget side (the page construction, the destructor
    // OnMessage, Notify, the popup / tab editor, the settings, the console helper) is SwgCuiChatWindowMediator; the chat room
    // events are SwgCuiChatWindowRoomCallbacks (chat/screens).
    // Members of the original used here: +a0 UITabbedPane *tabs (active tab index at pane +0x134), +d0 vector<Tab *> *tabVector, +e4 int sceneType.

    // CuiSystemMessageManagerData: +0 flags (bit 4: quest message), +0x1c the text
    struct SystemMessage
    {
        SystemMessage() : flags(0) {}
        uint8_t flags;
        Unicode::String text;
    };

    // The tab strip (UITabbedPane in the original: getTabCount, setActiveTab, the active index read at +0x134).
    class TabPane
    {
    public:
        virtual ~TabPane() {}
        virtual int getTabCount() const = 0;
        virtual int getActiveTabIndex() const = 0;
        virtual void setActiveTab(int index) = 0;
        virtual void tabAdded(Tab &tab) = 0;
        // the widget part of removeTab (the tab's data object leaves the data source, the active index stays valid); `index` is the index the tab had
        virtual void tabRemoved(Tab &, int) {}
    };

    enum { kSceneTypeCount = 3 };
    static const int kHistorySceneType = 2;        // the initial value of the history scene type (the scene type whose windows keep the spatial chat history; see getHistorySceneType)

    // the payload views of the message callbacks the constructor connects (the transceivers live in libraries this one cannot link; the
    // production binding, SwgCuiChatWindowBindings in chat/screens, converts their payloads) -------------------------------------------------------------------
    // CuiChatRoomManagerStatusMessage: +0 sequence, +4 room id, +8 the text the window prints
    // CuiPersistentMessageManager::Data (PersistentMailData): only +0x50 status ('N' new, 'U' unread, 'R' read) is read

    SwgCuiChatWindow(int sceneType, TabPane *pane);
    ~SwgCuiChatWindow();

    int getSceneType() const { return m_sceneType; }
    // type * 0xc: the windows of a scene type; the first one is the root window
    static std::vector<SwgCuiChatWindow *> &getWindows(int sceneType);
    void registerWindow();                                               // what the constructor does with the list
    void unregisterWindow();

    Tab *getTab(int index);
    const Tab *getTab(int index) const;
    Tab *getActiveTab();
    int getTabCount() const { return static_cast<int>(m_tabVector.size()); }
    void nextTab();
    void prevTab();
    void setActiveTab(int index);
    int findChatTabByTabId(int id) const;
    static Tab *staticFindChatTabByTabId(int tabId, SwgCuiChatWindow *&chatWindow, int &index);

    Tab *addTab(const ChannelId &id, const Unicode::String &value);
    void addTab(Tab &tab);                                               // the vector and the pane notification; the mediator's pane builds the page data

    void appendTextToChannel(const ChannelId &id, const Unicode::String &str, bool create = false);
    void appendTextToCurrentTab(const Unicode::String &str);
    // Game::Messages::DebugPrintUi (SwgCuiChatMessages::emitDebugPrintUi); the receiver onDebugPrintUi of every registered window (connected by the constructor
    // Bound to CommandCppFuncs::Services::printToChat, which the chat system host (CuiChatSystemHost::printToChat) and the command functions print through
    static void printPrelocalizedChat(const Unicode::String &text);
    void appendTextToDefaultChannel(const Unicode::String &str);         // the channel "none": every tab

    void onSpatialChatReceived(const Unicode::String &str);
    void onSystemMessageReceived(const SystemMessage &msg);
    void onCombatSpamReceived(const std::pair<Unicode::String, int> &payload);
    void onSocialReceived(const Unicode::String &str);
    // ChatPersistentMessageToClientData: +0 ChatAvatarId fromCharacterName, +0x24 the message text (the other members are not read here)
    struct PersistentMessage
    {
        ChatAvatarId fromCharacterName;
        Unicode::String message;
    };
    // onPmReceived is the window's CuiInstantMessageManager::Messages::MessageReceived receiver: the payload is a
    // CuiInstantMessageManagerElement (+0 ChatAvatarId, +0x24 the text), not a persistent message as the name says; the name is kept (tests use it)
    void onPmReceived(const PersistentMessage &data);
    void onInstantMessageReceived(const ChatAvatarId &from, const Unicode::String &message);   // the same function, named after its transceiver

    // the receivers of the remaining message callbacks of the constructor (the payload conversion is the binding's)
    void onChatRoomStatusMessage(const Unicode::String &text);           // StatusMessage -> the default channel (every tab)
    void onDebugPrintUi(const Unicode::String &text);                    // Game::Messages::DebugPrintUi -> the current tab
    void onInstantMessageFailed(const Unicode::String &text);            // CuiInstantMessageManager MessageFailed -> the default channel
    void onPersistentMessageHeaderReceived(char status);                 // a new mail header ('N') -> "ui_pm new_message_received" on the default channel
    void onChatRoomCreateFailed(const Unicode::String &text);
    void onChatRoomJoinFailed(const Unicode::String &text);
    void onChatRoomDestroyFailed(const Unicode::String &text);           // the string of the pair<node, string> payload, +4
    void onMatchFoundResultString(const Unicode::String &text);          // the match making channel, coloured TT_matchMaking (0xc), filtered
    void onQuickMatchFoundResultString(const Unicode::String &text);
    void onWhoStatusMessage(const Unicode::String &text);                // PlayerObject::Messages::WhoStatusMessage -> the current tab, coloured TT_systemMessage
    // PlayerCreatureController::Messages::CharacterMatchRetrieved.  `lines` are WhoManager::buildResultStrings of the results, `resultCount` the
    // number of results, `maximumResults` WhoManager's limit
    void onCharacterMatchRetrieved(const std::vector<Unicode::String> &lines, size_t resultCount, int maximumResults);
    void onShowFriendListMessage();                                      // CommunityManager ShowFriendListMessage -> the friend list in the current tab
    void onShowIgnoreListMessage();                                      // CommunityManager ShowIgnoreListMessage -> the ignore list in the current tab
    void onFriendOnlineStatusChanged(const Unicode::String &name);       // CommunityManager FriendOnlineStatusChanged

    // the vector part: the tab leaves the window (the pane is told through TabPane::tabRemoved); null when there is no tab at `index`
    Tab *takeTab(int index);

    // the spatial chat history kept for windows opened later
    static void pushChatHistory(const Unicode::String &str);
    static const std::deque<Unicode::String> &getChatHistory();
    static int getChatHistoryCharacterCount();
    static void clearChatHistory();                                      // the count and the deque
    // a window of another scene type than the history's gets the history as spatial chat, then its scene type keeps the history and the
    // history restarts empty
    static void replayChatHistory(SwgCuiChatWindow *window);
    static int getHistorySceneType();
    static void setHistorySceneTypeForTest(int sceneType);

private:
    TabPane *m_pane;
    std::vector<Tab *> m_tabVector;
    int m_sceneType;
    // the receivers of Game::Messages::DebugPrintUi and PlayerObject::Messages::WhoStatusMessage, connected where the window joins the per-scene
    // list (registerWindow) and gone when it leaves it (SwgCuiChatMessages.h); the third text message, ChatStartInput, needs the command line and is the mediator's
    std::unique_ptr<MessageDispatch::Callback> m_messageCallback;
};

#endif
