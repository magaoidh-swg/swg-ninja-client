// SwgCuiChatWindowMediator.h -- the widget side of SwgCuiChatWindow: the page binding (Input / Output / tabs / collapse buttons), the tab strip over a UITabbedPane, the command line
// (parser, strategy, Enter handling), the receivers of the chat messages and the activation / collapse behaviour, the tab popup menu, the tab drag and drop (a tab moved into
// another window, a tab dropped into the world opens a new window), torn-off windows, the output font size, the settings of the window and its tabs.
//
// The original is ONE object: the widget glue below and the routing core (SwgCuiChatWindow of SwgCuiChatWindowTypes.h: tab vector, channel routing, the receivers of the chat
// messages) share it.  This code keeps the core as its own class (its constructor takes a TabPane, not a page) and wraps it here; the mediator
// owns one core and registers it in the per-scene window list exactly where the original constructor pushes `this`.
//
// The transceivers of most message callbacks of the constructor live in libraries this one cannot link (the chat room manager, the instant / persistent message managers,
// the community managers, the tab editor of chat/screens): Hooks::connectWindowCallbacks (bound by SwgCuiChatWindowBindings, chat/screens) connects them for each window.
// NOT implemented (logged UNIMPLEMENTED once): the IME enable of performActivate.  The three text
// messages ChatStartInput / DebugPrintUi / WhoStatusMessage are declared in SwgCuiChatMessages.h; the root window's CommandParserRequest receiver is connected through Hooks::connectCommandRequest.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SWGCUICHATWINDOWMEDIATOR_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SWGCUICHATWINDOWMEDIATOR_H

#include "CuiChatParserStrategy.h"
#include "CuiConsoleHelper.h"
#include "CuiMediator.h"
#include "Message.h"
#include "Receiver.h"
#include "SwgCuiChatWindowTypes.h"
#include "SwgCuiCommandParserDefault.h"
#include "Transceiver.h"
#include "UIEventCallback.h"
#include "UINotification.h"
#include "UITypes.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class CommandParserHistory;
class CuiMessageBox;
class CuiWorkspace;
class UIButton;
class UIPage;
class UIText;
class UITextbox;
class UITabbedPane;
class UIWidget;

class SwgCuiChatWindowMediator;

// SwgCuiChatWindow::SwgCuiChatWindowAction (8 bytes: the vtable, +4 the window): the object the 23 chat action ids
// (chatTab*, chatCollapse, chatCursor*, chatHistory*, chatCommandCompletion, chatBackspace, chatDelete, chatEnter, chatFont*) are registered with.
class ActionHandler
{
public:
    virtual ~ActionHandler() {}
    virtual bool performAction(const std::string &id, const Unicode::String &params) const = 0;
};

class SwgCuiChatWindowMediator : public CuiMediator, public UIEventCallback, public UINotification, public SwgCuiCommandParserDefault::HistorySource
{
public:
    struct Hooks
    {
        // the second parser added below the default one (SwgCuiCommandParserUI); the strategy owns what is returned
        std::function<CommandParser *()> createSocialsParser;
        // the strategy's "commands" parser (CuiCommandTableParser, cuiGame/chat; bound by SwgCuiChatWindowBindings)
        std::function<CommandParser *()> createAuxParser;
        // CuiPreferences::getModalChat (a per-scene byte): unset reads as false (logged UNIMPLEMENTED once)
        std::function<bool()> getModalChat;
        // CuiActionManager::addAction(id, action, 0) / removeAction(action) for the chat window's actions (the library cannot reach cuiGame/settings)
        std::function<void(const std::string &id, ActionHandler *action)> addAction;
        std::function<void(ActionHandler *action)> removeAction;
        // a route of the process-wide CommandParserRequest transceiver (CuiMessageQueueManager::executeCommandByString, the hot keys' "/command" lines) to the ROOT
        // window's strategy onCommand.  The original never connects it (nothing there references the strategy's onCommand); the production route is connectCommandRequest below.
        // The hook stays for a host that wants the strategy (a test); the binding does the connecting and answers the handle (released with the window)
        std::function<std::shared_ptr<void>(CuiChatParserStrategy &strategy)> connectCommandParser;
        // the root window's receiver (the constructor connects an OwnedTransceiver of the CommandParserRequest transceiver, connect): the transceiver
        // lives in the core library, so the binding connects it to window.onCommandParserRequest(payload.first) and answers the handle that keeps the connection (released
        // with the window)
        std::function<std::shared_ptr<void>(SwgCuiChatWindowMediator &window)> connectCommandRequest;
        // two of the message callbacks the end of the constructor connects for EVERY chat window (the Callback list at +0xc8): the combat spam
        // (CuiCombatManager::Messages::CombatSpam -> onCombatSpamReceived) and the system messages
        // (CuiSystemMessageManager::Messages::Received -> onSystemMessageReceived with the translated text +0x1c).  Their transceivers
        // live in libraries this one cannot link, so the binding connects them to the window's core and answers the handle that keeps the connections (released with
        // the window, before the core).  Unset: the window gets neither (logged UNIMPLEMENTED once).
        std::function<std::shared_ptr<void>(SwgCuiChatWindow &core)> connectMessageCallbacks;
        // the other message callbacks of the +0xc8 list (the chat room manager's thirteen events and four room id changes, the instant message received / failed,
        // the persistent message header, the tab editor's ChangeCompleted, the match making strings, the character match results, the friend / ignore lists and the friend
        // online status).  The socials are connected by cuiGame/hosts' SocialChatBinding.  Answers the handle that keeps the connections.
        std::function<std::shared_ptr<void>(SwgCuiChatWindowMediator &window)> connectWindowCallbacks;
        // updateParserChatRoom: CuiChatRoomManager::findRoomNode(name) (the room id +0xc of the node; false when the room is unknown), the planet / group
        // guild room ids, and SwgCuiCommandParserChatRoom's current room
        std::function<bool(const std::string &name, uint32_t &roomId)> findChatRoomId;
        std::function<uint32_t()> getPlanetRoomId;
        std::function<uint32_t()> getGroupRoomId;
        std::function<uint32_t()> getGuildRoomId;
        std::function<void(uint32_t roomId)> setChatRoomParserRoom;
        // the TabEditor of the workspace (with the type), else a new one (into the workspace page, setSettingsAutoSizeLocation
        // addMediator); then activate, focusMediator and setTab
        std::function<void(SwgCuiChatWindowMediator &window, const SwgCuiChatWindow::Tab &tab)> openTabEditor;
        // CuiDragInfo(widget) / ~CuiDragInfo: the drag type (+0x38; 2 = Command), the command string (+0xc "CmdStr") and the command value (+0x3c
        // valid flag +0x40)
        std::function<void(const UIWidget &dragged, int &type, std::string &cmdStr, float &value, bool &valueValid)> readDragInfo;
        // CuiActionManager::performAction (the popup's "tab_channel_join" opens "chatRoomBrowser")
        std::function<void(const std::string &action, const Unicode::String &params)> performAction;
    };
    static Hooks &hooks();
    static void resetHooks();

    // `sceneType`: 0 ground, 1 space (CuiMessageBoxes use 2: the history window); `createDefaultTabs`: the tab set of the root window (with localization off)
    // `tabId`: the id of a torn-off (non-root) window (0: the next free one of the scene); the root window keeps 0.
    SwgCuiChatWindowMediator(UIPage &page, int sceneType, bool createDefaultTabs, int tabId = 0);

    SwgCuiChatWindow &getCore() { return *m_core; }
    UITabbedPane *getTabs() const { return m_tabs; }
    UIText *getOutput() const { return m_output; }
    UITextbox *getInput() const { return m_input; }
    UIText *getChannelText() const { return m_channelText; }
    SwgCuiCommandParserDefault *getParser() const { return m_parser; }
    CuiChatParserStrategy *getStrategy() const { return m_strategy; }
    int getSceneType() const { return m_sceneType; }
    bool isCollapsed() const;
    bool isRootWindow() const;                                                    // the first window of the scene's list
    // the mediator of a routing core (null for a core that no mediator owns)
    static SwgCuiChatWindowMediator *findByCore(const SwgCuiChatWindow &core);
    // the windows of a scene type, root first (the mediators of SwgCuiChatWindow::getWindows)
    static void getWindows(int sceneType, std::vector<SwgCuiChatWindowMediator *> &windows);

    // ---- activation / the command line ---------------------------------------------------------------------------------------------------------------
    void updateInput(bool focusInput, bool force, bool movedWorkspace);
    void refreshActiveTab();
    void updateParserChatRoom();                                                  // the chat room id of the tab's default channel goes to the strategy
    // NOT original code: the stand-in for the CuiConsoleHelper that owns Input in the original; Enter parses the typed line through the strategy
    // and prints the answer in the window
    void submitInput();
    // the CuiConsoleHelper the original creates over Input / Output (+0xbc); null when the page has no Input / Output
    CuiConsoleHelper *getConsole() const { return m_console; }
    CommandParserHistory *getCommandHistory() const { return m_commandHistory; }
    // SwgCuiChatWindowAction::performAction: the chat actions; false for an id the window does not handle
    bool performChatAction(const std::string &id, const Unicode::String &params);
    // the callback of the static chat-start message (the HUD routes startChat / startChatCommand / startChatGroup / startChatTell): the command line takes the keyboard
    // (updateInput(true, true, false)); a non-empty text is put into Input and the caret goes to its end
    void startChatWithText(const Unicode::String &text);
    void toggleCollapse();                                                        // nothing outside a workspace
    void selectNextTab();
    void selectPreviousTab();
    void appendOutput(const Unicode::String &text);                              // the console helper's output append
    void scrollOutputToEnd();
    void collapse();                                                              // the collapsing half (visibility, the page resize)
    void expand();                                                                // the expanding half
    void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    // the typed lines, oldest first: the console helper's CommandParserHistory (newest first) reversed; a window without a helper keeps its own list
    const std::vector<Unicode::String> &getInputHistory() const;
    virtual void getHistory(std::vector<Unicode::String> &lines) const;           // CuiConsoleHelper +4 (SwgCuiCommandParserDefault::HistorySource)

    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code notificationCode);
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnTabbedPaneChanged(UIWidget *context);
    virtual void OnPopupMenuSelection(UIWidget *context);
    // NOT an override in the original (slot 11 stays the UIEventCallback default): the stand-in for the buttons' CuiAction route to the toggle
    virtual void OnButtonPressed(UIWidget *context);

    // ---- tabs ------------------------------------------------------------------------------------------------------------------------------------------------
    void createDefaultTabs(bool localizeNames);
    SwgCuiChatWindow::Tab *addTab(const SwgCuiChatWindow::ChannelId &id, const Unicode::String &text);       // through the core
    void addTab(SwgCuiChatWindow::Tab &tab);                                      // the window takes the tab
    // the tab at `index` leaves the window (its data object leaves the strip, the active tab stays valid, a torn-off window without tabs deactivates); the caller
    // owns the returned tab (null when there is none)
    SwgCuiChatWindow::Tab *removeTab(int index);
    void openTabEditor(int index);
    void onTabEditorChangeCompleted(const SwgCuiChatWindow::Tab &edited);        // TabEditor::Messages::ChangeCompleted
    // the "chatTab <id>" action: the window holding the tab selects it and takes the focus; false when no window holds it
    static bool selectTabByTabId(int tabId);
    // a new torn-off window of this scene type over a copy of this page (`tabId` 0: the next free id); `activate`: it joins the workspace, activates and takes the
    // focus.  Null outside a workspace.
    SwgCuiChatWindowMediator *createNewWindow(int tabId, bool activate);
    // a copy of the tab at `index` joins a new window at `location` (`newWindow`) or this one, the original leaves the window it came from (only when the copy went
    // to another window); answers the window that took the copy
    SwgCuiChatWindowMediator *moveTab(int index, const UIPoint &location, bool newWindow);
    // SwgCuiHudWindowManager on a chat tab dropped into the world: the window of the current scene type holding the tab moves it into a new window at
    // `location`; false when no window holds it
    static bool dropTabIntoWorld(const UIPoint &location, int tabId);
    // the closed callback of the reset confirmation (CuiMessageBox::createYesNoBox at +0xd8, connected to its closed transceiver);
    // completed OK / Yes (+0x2c 1 or 4): every tab goes, the default tabs come back localized
    void onResetDefaultsClosed(const CuiMessageBox &box);
    CuiMessageBox *getResetDefaultsBox() const { return m_resetDefaultsBox; }    // +0xd8
    int getPopupTabIndex() const { return m_popupTabIndex; }                     // +0xd4

    // ---- the output font size and the key click ---------------------------------------------------------------------------------------------------------------
    // the font index of Output ("FontIndex") moves by `delta` (clamped to the chat font sizes, ConfigClientUserInterface); the text style of the new size
    // (CuiFontSizer::findTextStyle) replaces Output's, the root window also stores the index as the default (CuiChatManager); the scroll position is kept
    void stepFontSize(int delta);
    static void stepAllFontSizes(int delta);                                      // the chatFontBigger / chatFontSmaller actions
    static void resetDefaultFontSize();                                           // the CuiChatManager font size callback: the root window's Output
    static void updateKeyClick();                                                 // the key click callback: the root window's Input

    // ---- the message receivers that need the widget side -------------------------------------------------------------------------------------------------------
    // CuiConsoleHelper::Messages::OutputGenerated: text this window's helper produced goes to the current tab (and is claimed)
    void onConsoleOutputGenerated(const CuiConsoleHelperOutputGenerated &output);
    // the root window's CuiMessageQueueManager CommandParserRequest receiver (the command goes to the console helper when this window's scene type is the current
    // one); the production route of the request (Hooks::connectCommandRequest), as in the original
    void onCommandParserRequest(const std::string &command);

    // ---- settings ----------------------------------------------------------------------------------------------------------------------------------------------
    virtual void saveSettings() const;
    virtual void loadSettings();
    virtual void update(float deltaTimeSecs);

protected:
    virtual ~SwgCuiChatWindowMediator();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    static bool getModalChat();                                                   // through Hooks::getModalChat
    CuiWorkspace *getWorkspace();                                                 // +0x2c as the concrete workspace
    void setTabIconAndColor(int index, bool modified);
    bool readChatTabDrag(const UIWidget &dragged, int &tabId) const;              // the CuiDragInfo test of the DragOver / DragEnd cases

    class Pane : public SwgCuiChatWindow::TabPane
    {
    public:
        explicit Pane(SwgCuiChatWindowMediator &owner) : m_owner(owner) {}
        virtual int getTabCount() const;
        virtual int getActiveTabIndex() const;                                    // +0x134
        virtual void setActiveTab(int index);
        virtual void tabAdded(SwgCuiChatWindow::Tab &tab);                        // the tab's data object in the pane's data source
        virtual void tabRemoved(SwgCuiChatWindow::Tab &tab, int index);           // the data object leaves, the active index stays valid
    private:
        SwgCuiChatWindowMediator &m_owner;
    };
    friend class Pane;

    // the CallbackReceivers of the CuiChatManager font size / key click callbacks (one of each per scene type),
    // attached by the root window of a scene type, detached when the last window of the type goes
    static void attachChatManagerReceivers(int sceneType);
    static void detachChatManagerReceivers(int sceneType);

    Pane m_pane;
    SwgCuiChatWindow *m_core;
    int m_sceneType;                                                              // +0xe4
    UITextbox *m_input;                                                           // +0x98 "Input"
    UIText *m_output;                                                             // +0x9c "Output"
    UITabbedPane *m_tabs;                                                         // +0xa0 the tab strip
    UIButton *m_buttonCollapse;                                                   // +0xa4
    UIButton *m_buttonExpand;                                                     // +0xa8
    UIText *m_channelText;                                                        // +0xcc "textChannel"
    UIPage *m_collapsingPage;                                                     // +0xac
    UIPage *m_persistentPage;                                                     // +0xb0
    SwgCuiCommandParserDefault *m_parser;
    CuiChatParserStrategy *m_strategy;                                            // +0xb8
    // the CuiConsoleHelperParserStrategy view of the strategy (the original's CuiChatParserStrategy derives both interfaces)
    class ConsoleStrategy : public CuiConsoleHelperParserStrategy
    {
    public:
        explicit ConsoleStrategy(CuiChatParserStrategy &strategy) : m_strategy(strategy) {}
        virtual bool parse(const Unicode::String &str, Unicode::String &result) const { return m_strategy.parse(str, result); }
        virtual bool tabCompleteToken(const Unicode::String &str, size_t tokenPos, std::vector<Unicode::String> &results, size_t &tokenStart, size_t &tokenEnd) const
        {
            return m_strategy.tabCompleteToken(str, tokenPos, results, tokenStart, tokenEnd);
        }
    private:
        CuiChatParserStrategy &m_strategy;
    };
    class Action : public ActionHandler
    {
    public:
        explicit Action(SwgCuiChatWindowMediator &owner) : m_owner(owner) {}
        virtual bool performAction(const std::string &id, const Unicode::String &params) const { return m_owner.performChatAction(id, params); }
    private:
        SwgCuiChatWindowMediator &m_owner;
    };
    CommandParserHistory *m_commandHistory;                                       // +0xb4
    ConsoleStrategy *m_consoleStrategy;
    CuiConsoleHelper *m_console;                                                  // +0xbc
    std::shared_ptr<void> m_commandParserConnection;                              // the strategy route, unbound in production
    std::shared_ptr<void> m_commandRequestConnection;                             // the root window's receiver of the CommandParserRequest transceiver
    std::shared_ptr<void> m_messageCallbacks;                                     // the combat spam / system message callbacks of +0xc8 (Hooks::connectMessageCallbacks)
    std::shared_ptr<void> m_windowCallbacks;                                      // the other callbacks of +0xc8 (Hooks::connectWindowCallbacks)
    MessageDispatch::Callback m_callback;                                         // +0xc8: the callbacks this library connects itself (CuiConsoleHelper OutputGenerated)
    CuiMessageBox *m_resetDefaultsBox;                                            // +0xd8 (kept after performDeactivate closed it, like the original)
    bool m_resetDefaultsBoxConnected = false;                                     // the closed callback entry of +0xc8 is connected
    bool m_resetDefaultsBoxClosed = false;                                        // performDeactivate closed the box (once)
    Action *m_action;                                                             // +0xc4 (root window only)
    MessageDispatch::MemberFunctionReceiver<SwgCuiChatWindowMediator> m_receiver;       // +0x8c
    mutable std::vector<Unicode::String> m_history;
    bool m_consoleEnabled;                                                        // +0xc0 (1 from the constructor): ConGenericMessage text is shown only while set
    int m_popupTabIndex;                                                          // +0xd4 (-1)
    int m_tabId;                                                                  // +0xdc the window id
    bool m_loadingSettings;                                                       // +0xe0
public:
    int getWindowId() const { return m_tabId; }
};

#endif
