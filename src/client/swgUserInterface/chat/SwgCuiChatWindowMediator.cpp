// SwgCuiChatWindowMediator.cpp -- see SwgCuiChatWindowMediator.h.
#include "SwgCuiChatWindowMediator.h"

#include "Callback.h"
#include "ChatLogManager.h"
#include "CommandParserHistory.h"
#include "ConfigClientUserInterfaceChat.h"
#include "CuiChatExternals.h"
#include "CuiChatHost.h"
#include "CuiChatManager.h"
#include "CuiFontSizer.h"
#include "CuiIoWin.h"
#include "CuiManager.h"
#include "CuiMessageBox.h"
#include "CuiSpatialChatManager.h"
#include "CuiWorkspace.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "MiscServerClientMessages.h"
#include "StringId.h"
#include "SwgCuiChatMessages.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UIPopupMenuStyle.h"
#include "UIText.h"
#include "UITabbedPane.h"
#include "UITextbox.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>

namespace
{
    SwgCuiChatWindowMediator::Hooks s_hooks;

    // the default tab tables (windows of the ground scene: 4 rows; space: 2 rows): the first entry of a row is the tab's default channel, the following ones (up to 5,
    // 0 ends the row) are the channels it also shows
    const int kGroundTabs[4][6] = { { 2, 11, 6, 5, 7, 8 }, { 4, 6, 5, 8, 0, 0 }, { 3, 3, 0, 0, 0, 0 }, { 11, 11, 0, 0, 0, 0 } };
    const int kSpaceTabs[2][6] = { { 2, 11, 6, 5, 7, 8 }, { 11, 11, 0, 0, 0, 0 } };

    // the static strings of the window (initialisers): the popup item names, the drag command prefix and the settings keys
    const char *const kItemTabAdd = "tab_add";
    const char *const kItemTabClone = "tab_clone";
    const char *const kItemTabDelete = "tab_delete";
    const char *const kItemTabChannels = "tab_channels";
    const char *const kItemTabChannelJoin = "tab_channel_join";
    const char *const kItemFont = "font";
    const char *const kItemTabResetDefaults = "tab_reset_defaults";
    const std::string &chatTabCommandPrefix() { static const std::string s("/ui action chatTab "); return s; }   // its length is kept
    const char *const kSettingNumWindowsTurnOff = "numWindowsTurnOff";
    const char *const kSettingTornOffPrefix = "tornOffPrefix_";
    const char *const kSettingTornOffIndex = "tornOffIndex";                           // the window ids
    const char *const kSettingTabCount = "tornOffIndex";                               // the tab count: the 2005 binary uses the same literal
    const char *const kSettingActiveTab = "activeTab";
    const char *const kActionChatRoomBrowser = "chatRoomBrowser";

    // the collapse sizes (initialisers)
    const UILowerString &propLastLocation() { static const UILowerString p("LastLocation"); return p; }
    const UILowerString &propLastMinimumSize() { static const UILowerString p("LastMinimumSize"); return p; }
    const UILowerString &propLastSize() { static const UILowerString p("LastSize"); return p; }

    // the tab button colours without and with unseen text: the original initialises all four bytes of both to 0xff
    const UIColor kTabColorSeen(255, 255, 255, 255);
    const UIColor kTabColorUnseen(255, 255, 255, 255);

    // the StringIds of the popup menu, the reset confirmation and the recreated default tabs (the static StringIds; table / text read from their initialisers)
    const StringId &menuTabAdd() { static const StringId id("ui", "chat_tab_menu_tab_add"); return id; }
    const StringId &menuJoinChannel() { static const StringId id("ui", "chat_tab_menu_join_channel"); return id; }
    const StringId &menuFontSize() { static const StringId id("ui", "chat_tab_menu_font_size"); return id; }
    const StringId &menuResetDefaults() { static const StringId id("ui", "chat_tab_menu_reset_defaults"); return id; }
    const StringId &menuTabClone() { static const StringId id("ui", "chat_tab_menu_tab_clone"); return id; }
    const StringId &menuTabDelete() { static const StringId id("ui", "chat_tab_menu_tab_delete"); return id; }
    const StringId &menuTabChannels() { static const StringId id("ui", "chat_tab_menu_tab_channels"); return id; }
    const StringId &confirmResetDefaults() { static const StringId id("ui", "chat_tab_confirm_reset_defaults"); return id; }
    const StringId &tabDefaultRecreated() { static const StringId id("ui", "chat_tab_default_recreated"); return id; }

    UIString toUi(const Unicode::String &s) { return UIString(s.begin(), s.end()); }
    Unicode::String fromUi(const UIString &s) { return Unicode::String(s.begin(), s.end()); }

    // the mediator of each routing core (the original is one object)
    std::map<const SwgCuiChatWindow *, SwgCuiChatWindowMediator *> &mediatorsByCore()
    {
        static std::map<const SwgCuiChatWindow *, SwgCuiChatWindowMediator *> m;
        return m;
    }

    // the next window id of a torn-off window per scene type
    int s_nextWindowId[SwgCuiChatWindow::kSceneTypeCount] = { 1, 1, 0 };

    // the CuiChatManager receivers
    class FontSizeReceiver : public CallbackReceiver
    {
    public:
        virtual void performCallback() { SwgCuiChatWindowMediator::resetDefaultFontSize(); }
    };
    class KeyClickReceiver : public CallbackReceiver
    {
    public:
        virtual void performCallback() { SwgCuiChatWindowMediator::updateKeyClick(); }
    };
    FontSizeReceiver s_fontSizeReceivers[SwgCuiChatWindow::kSceneTypeCount];
    KeyClickReceiver s_keyClickReceivers[SwgCuiChatWindow::kSceneTypeCount];
    bool s_receiversAttached[SwgCuiChatWindow::kSceneTypeCount] = { false, false, false };

    int clampSceneType(int sceneType) { return (sceneType >= 0 && sceneType < SwgCuiChatWindow::kSceneTypeCount) ? sceneType : 0; }
}

SwgCuiChatWindowMediator::Hooks &SwgCuiChatWindowMediator::hooks() { return s_hooks; }
void SwgCuiChatWindowMediator::resetHooks() { s_hooks = Hooks(); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the tab strip
int SwgCuiChatWindowMediator::Pane::getTabCount() const { return m_owner.m_tabs ? static_cast<int>(m_owner.m_tabs->GetTabCount()) : 0; }
int SwgCuiChatWindowMediator::Pane::getActiveTabIndex() const { return m_owner.m_tabs ? static_cast<int>(m_owner.m_tabs->GetActiveTab()) : 0; }

void SwgCuiChatWindowMediator::Pane::setActiveTab(int index)
{
    if (m_owner.m_tabs)
        m_owner.m_tabs->SetActiveTab(index);
}

// the part after the vector push_back: the tab's data object of the strip
void SwgCuiChatWindowMediator::Pane::tabAdded(SwgCuiChatWindow::Tab &tab)
{
    SwgCuiChatWindowMediator &window = m_owner;
    tab.Listen(&window);
    if (!window.m_tabs)
        return;
    UIDataSource *const source = window.m_tabs->GetDataSource();                    // +0x138
    if (!source)
    {
        CuiChatExternals::unimplemented("SwgCuiChatWindowMediator: the tab strip has no data source (uses the one of the page)");
        return;
    }
    UIData *const data = new UIData;
    data->SetName(Unicode::wideToNarrow(tab.getName()));
    data->SetProperty(UITabbedPane::DataProperties::Text, toUi(tab.getName()));       // vtable +0x2c
    data->SetPropertyNarrow(UITabbedPane::DataProperties::DATA_DRAGTYPE, "Command"); // CuiDragInfo::DragTypes::Command
    // "CmdStr=/ui action chatTab <id>;DragCommandValue=<id>" (are CuiDragInfo's "CmdStr" / "DragCommandValue"; the id text is)
    char idText[32];
    std::snprintf(idText, sizeof(idText), "%d", tab.getTabId());                     // +0x70
    const std::string extra = std::string("CmdStr=") + chatTabCommandPrefix() + idText + ";DragCommandValue=" + idText;
    data->SetProperty(UITabbedPane::DataProperties::DATA_EXTRA_PROPS, Unicode::narrowToWide(extra));    // vtable +0x2c
    data->SetPropertyNarrow(UITabbedPane::DataProperties::DATA_TARGET, "output.text");
    data->SetPropertyBoolean(UITabbedPane::DataProperties::DATA_CONTEXT_TO_PARENT, true);
    data->SetPropertyBoolean(UITabbedPane::DataProperties::DATA_DROP_TO_PARENT, true);
    // the icon of a tab without unseen text is never set in this build: no IconPath
    data->SetPropertyColor(UITabbedPane::DataProperties::DATA_ICON_COLOR, kTabColorSeen);
    source->AddChild(data);                                                           // vtable +0x40
    if (window.isActive())                                                            // +0x1c & 0x800
        window.saveSettings();                                                        // vtable +0x14
}

// the widget part: the data object of the tab leaves the strip; a tab at or before the active one moves the active index back
void SwgCuiChatWindowMediator::Pane::tabRemoved(SwgCuiChatWindow::Tab &tab, int index)
{
    SwgCuiChatWindowMediator &window = m_owner;
    tab.StopListening(&window);
    if (!window.m_tabs)
        return;
    const int active = static_cast<int>(window.m_tabs->GetActiveTab());              // +0x134, read before the erase
    UIDataSource *const source = window.m_tabs->GetDataSource();                    // +0x138
    UIData *const data = source ? source->GetChildByPosition(static_cast<unsigned long>(index)) : nullptr;
    if (!data)
    {
        Warning("No data object");
        return;
    }
    source->RemoveChild(data);                                                        // vtable +0x44
    if (index <= active)
        window.m_tabs->SetActiveTab(std::max(active - 1, 0));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiChatWindowMediator::SwgCuiChatWindowMediator(UIPage &page, int sceneType, bool createDefaultTabsFlag, int tabId)
: CuiMediator("SwgCuiChatWindow", page),
  UIEventCallback(),
  UINotification(),
  m_pane(*this),
  m_core(nullptr),
  m_sceneType(sceneType),
  m_input(nullptr),
  m_output(nullptr),
  m_tabs(nullptr),
  m_buttonCollapse(nullptr),
  m_buttonExpand(nullptr),
  m_channelText(nullptr),
  m_collapsingPage(nullptr),
  m_persistentPage(nullptr),
  m_parser(nullptr),
  m_strategy(nullptr),
  m_commandHistory(nullptr),
  m_consoleStrategy(nullptr),
  m_console(nullptr),
  m_callback(),
  m_resetDefaultsBox(nullptr),                                                        // +0xd8
  m_action(nullptr),
  m_receiver(*this, &SwgCuiChatWindowMediator::receiveMessage),
  m_consoleEnabled(true),                                                             // +0xc0 = 1
  m_popupTabIndex(-1),                                                                // +0xd4
  m_tabId(0),                                                                         // +0xdc
  m_loadingSettings(false)                                                            // +0xe0
{
    getCodeDataObject(TUITextbox, m_input, "Input", false);
    getCodeDataObject(TUIText, m_output, "Output", false);
    getCodeDataObject(TUITabbedPane, m_tabs, "Tabs", false);
    getCodeDataObject(TUIButton, m_buttonCollapse, "buttonCollapse", false);
    getCodeDataObject(TUIButton, m_buttonExpand, "buttonExpand", false);
    getCodeDataObject(TUIText, m_channelText, "textChannel", false);
    // the buttons lose their OnPress script (vtable +0x24 = RemoveProperty = UIButton "OnPress")
    if (m_buttonExpand)
        m_buttonExpand->RemoveProperty(UIButton::PropertyName::OnPress);
    if (m_buttonCollapse)
        m_buttonCollapse->RemoveProperty(UIButton::PropertyName::OnPress);
    if (m_buttonExpand)
        m_buttonExpand->SetVisible(false);                                           // vtable +0xb4(0)
    if (m_buttonCollapse)
        m_buttonCollapse->SetVisible(true);
    getCodeDataObject(TUIPage, m_collapsingPage, "collapsingPage", false);
    getCodeDataObject(TUIPage, m_persistentPage, "persistentPage", false);

    m_core = new SwgCuiChatWindow(sceneType, &m_pane);
    mediatorsByCore()[m_core] = this;
    const bool isRoot = SwgCuiChatWindow::getWindows(clampSceneType(sceneType)).empty();      // the list is empty: this is the first window of the scene (param_2)

    // the command line: the default parser (with the aliases and the sub parsers) behind the strategy that decides between "/command" and chat
    m_parser = new SwgCuiCommandParserDefault(this);                                  // parser, console helper
    CommandParser *socials = s_hooks.createSocialsParser ? s_hooks.createSocialsParser() : nullptr;
    CommandParser *aux = s_hooks.createAuxParser ? s_hooks.createAuxParser() : nullptr;
    if (!socials || !aux)
        CuiChatExternals::unimplemented("SwgCuiChatWindowMediator: the socials / commands parsers of the strategy are not bound");
    m_strategy = new CuiChatParserStrategy(m_parser, socials, aux);
    m_parser->setStrategy(m_strategy);
    // the original never connects the strategy's onCommand (it only makes the Callback at +0x18); the root
    // window's own receiver (connected below, after the tabs exist) is what the CommandParserRequest reaches.  The strategy hook stays for a host that wants the
    // strategy route (tests), unbound in production.
    if (isRoot && s_hooks.connectCommandParser)
        m_commandParserConnection = s_hooks.connectCommandParser(*m_strategy);        // the strategy route (not the original's)

    // the CommandParserHistory and the CuiConsoleHelper over Input / Output: it owns the Enter / arrow / Tab handling of the command line.
    // The chat window runs it without echo and without eating the Enter message: the window's own Enter route then drops the focus.
    m_commandHistory = new CommandParserHistory;
    if (m_input && m_output)
    {
        m_consoleStrategy = new ConsoleStrategy(*m_strategy);
        m_console = new CuiConsoleHelper(getPage(), *m_output, *m_input, m_consoleStrategy, m_commandHistory);
        m_console->setEcho(false);
        m_console->setEatEnterMessageOnInput(false);
    }

    m_receiver.connectToMessage("ConGenericMessage");
    m_receiver.connectToMessage("CuiIoWin::Messages::POINTER_INPUT_ACTIVE");
    m_receiver.connectToMessage("CuiSpatialChatManager::Messages::CHAT_RECEIVED");
    m_receiver.connectToMessage("ExecuteConsoleCommand");

    if (isRoot)
    {
        // the font size / key click receivers of the scene type join CuiChatManager's callbacks; the tab icons would be
        // attached here (vtable +0x10) -- nothing sets them in this build
        attachChatManagerReceivers(sceneType);
        // the 23 chat actions (chatTabNext ... chatEnter) of the action object at +0xc4
        m_action = new Action(*this);
        if (s_hooks.addAction)
        {
            static const char *const ids[] = { "chatTabNext", "chatTabPrev", "chatTabEdit", "chatTabNew", "chatTabKill", "chatCollapse", "chatIconify", "chatMaximize", "chatTab",
                "chatCursorLeftOneWord", "chatCursorRightOneWord", "chatCursorLeft", "chatCursorRight", "chatCursorHome", "chatCursorEnd", "chatHistoryUp", "chatHistoryDown",
                "chatCommandCompletion", "chatFontBigger", "chatFontSmaller", "chatBackspace", "chatDelete", "chatEnter" };
            for (size_t i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i)
                s_hooks.addAction(ids[i], m_action);
        }
        else
            CuiChatExternals::unimplemented("SwgCuiChatWindowMediator: the chat actions are not registered (Hooks::addAction, CuiActionManager): Enter, the cursor keys and the history do not reach the window");
        if (UIWidget *const close = getButtonClose())                                // +0x30: the root chat window cannot be closed
        {
            close->SetEnabled(false);
            close->SetVisible(false);
        }
    }
    else
    {
        // a window torn off the root one: no command line, no collapse buttons, closeable, the height of the collapsing page, with its own id in the scene
        if (m_persistentPage)
            m_persistentPage->SetVisible(false);                                      // vtable +0xb4(0)
        if (m_collapsingPage)
        {
            const UISize collapsingSize = m_collapsingPage->GetSize();                // +0x34 / +0x38
            const UISize minimum = getPage().GetMinimumSize();                       // +0x9c / +0xa0
            getPage().SetMinimumSize(UISize(minimum.x, std::min(collapsingSize.y, minimum.y)));
            getPage().SetSize(collapsingSize);                                        // vtable +0x78
            getPage().Pack();                                                         // vtable +0xec
            m_collapsingPage->SetSize(collapsingSize);
        }
        if (m_input)
            m_input->SetEnabled(false);
        if (m_persistentPage)
        {
            m_persistentPage->SetEnabled(false);
            m_persistentPage->SetVisible(false);
        }
        if (m_buttonCollapse)
            m_buttonCollapse->SetVisible(false);
        if (m_buttonExpand)
            m_buttonExpand->SetVisible(false);
        setState(MS_closeable);                                                       // +0x1c |= 4
        if (UIWidget *const close = getButtonClose())
        {
            close->SetEnabled(true);
            close->SetVisible(true);
        }
        // the next free id of the scene (1, 1, 0 for the scenes 0, 1, 2): an explicit id raises it past itself
        int &next = s_nextWindowId[clampSceneType(sceneType)];
        if (tabId == 0)
            m_tabId = next++;
        else
        {
            m_tabId = tabId;
            next = std::max(tabId + 1, next);
        }
        char name[0x80];
        std::snprintf(name, sizeof(name), "SwgCuiChatWindow_%d", m_tabId);
        setMediatorDebugName(name);
    }

    // the output starts at font index 0 and steps to the configured default
    if (m_output)
        m_output->SetPropertyInteger(CuiFontSizer::Properties::FontIndex(), 0);
    stepFontSize(CuiChatManager::getChatWindowFontSizeDefaultIndex());

    m_core->registerWindow();                                                         // push_back into the per-scene list
    // vtable +0x74 of the tab data source (UIDataSource::Clear): the page's own three sample tabs (Spatial, Planet, Combat of the .inc) are dropped, the tabs
    // come from createDefaultTabs / the saved settings only (without this the strip showed them twice)
    if (m_tabs)
        if (UIDataSource *const tabSource = m_tabs->GetDataSource())
            tabSource->Clear();
    if (createDefaultTabsFlag)
        createDefaultTabs(false);
    if (m_tabs)
        m_tabs->SetActiveTab(0);
    refreshActiveTab();
    if (m_output)
        m_output->SetVisible(true);                                                   // vtable +0xb4(1)

    // the root window of the scene (the first of the list) also keeps the CuiMessageQueueManager CommandParserRequest callback (the transceiver lives in the core
    // library, so Hooks::connectCommandRequest connects it and answers the handle) and updates every frame
    if (isRootWindow())
    {
        if (s_hooks.connectCommandRequest)
            m_commandRequestConnection = s_hooks.connectCommandRequest(*this);        // type OwnedTransceiver ->, connect
        else
            CuiChatExternals::unimplemented("SwgCuiChatWindowMediator: the CommandParserRequest receiver of the root window is not connected (Hooks::connectCommandRequest): the hot keys' command lines (\"/ui action ...\", \"/attack\") do nothing");
        setIsUpdating(true);
    }

    // the message callbacks of the +0xc8 list, connected for every window (root or torn off): the combat spam / system messages, the rest, the console
    // helper's output (its transceiver is this library's)
    if (s_hooks.connectMessageCallbacks)
        m_messageCallbacks = s_hooks.connectMessageCallbacks(*m_core);
    else
        CuiChatExternals::unimplemented("SwgCuiChatWindowMediator: the combat spam / system message callbacks are not connected (Hooks::connectMessageCallbacks)");
    m_callback.connect(*this, &SwgCuiChatWindowMediator::onConsoleOutputGenerated, static_cast<CuiConsoleHelper::Messages::OutputGenerated *>(nullptr));
    // Game::Messages::ChatStartInput: the HUD's startChat* routes are its senders (SwgCuiChatMessages.h).  DebugPrintUi and
    // PlayerObject's WhoStatusMessage are the routing core's, connected where the core joins the per-scene list (registerWindow above).
    m_callback.connect(*this, &SwgCuiChatWindowMediator::startChatWithText, static_cast<SwgCuiChatMessages::ChatStartInput *>(nullptr));
    if (s_hooks.connectWindowCallbacks)
        m_windowCallbacks = s_hooks.connectWindowCallbacks(*this);
    else
        CuiChatExternals::unimplemented("SwgCuiChatWindowMediator: the chat room / tell / mail / match making / friend list callbacks of are not connected (Hooks::connectWindowCallbacks)");

    updateKeyClick();
    if (m_input)
        registerMediatorObject(*m_input, true);                                       // not: the stand-in Enter route of OnMessage needs the Input's messages
    if (m_output)
        registerMediatorObject(*m_output, true);
    if (m_tabs)
        registerMediatorObject(*m_tabs, true);
    registerMediatorObject(getPage(), true);
    SwgCuiChatWindow::replayChatHistory(m_core);
}

SwgCuiChatWindowMediator::~SwgCuiChatWindowMediator()
{
    const int scene = clampSceneType(m_sceneType);
    // a torn-off window gives its tabs back to the root window of its scene
    std::vector<SwgCuiChatWindowMediator *> windows;
    getWindows(scene, windows);
    if (!windows.empty() && windows.front() != this && m_core && m_core->getTabCount() > 0)
    {
        SwgCuiChatWindowMediator *const root = windows.front();
        while (m_core->getTabCount() > 0)
        {
            SwgCuiChatWindow::Tab *const tab = removeTab(0);
            if (tab)
                root->addTab(*tab);
        }
    }

    m_receiver.disconnectAll();
    m_windowCallbacks.reset();                                                        // the +0xc8 list is deleted
    m_messageCallbacks.reset();
    if (m_resetDefaultsBox && m_resetDefaultsBoxConnected)
        m_callback.disconnect(m_resetDefaultsBox->getTransceiverClosed(), *this, &SwgCuiChatWindowMediator::onResetDefaultsClosed);
    m_resetDefaultsBoxConnected = false;
    if (m_core)
        for (int i = 0; i < m_core->getTabCount(); ++i)
            if (SwgCuiChatWindow::Tab *const tab = m_core->getTab(i))
                tab->StopListening(this);
    m_commandParserConnection.reset();
    m_commandRequestConnection.reset();
    if (m_action)
    {
        if (s_hooks.removeAction)
            s_hooks.removeAction(m_action);
        delete m_action;
        m_action = nullptr;
    }
    delete m_console;                                                                 // vtable +0x7c (removes its page callback)
    m_console = nullptr;
    delete m_consoleStrategy;
    m_consoleStrategy = nullptr;
    delete m_strategy;                                                                // vtable +8 (deletes the parsers it owns, the default parser included)
    m_strategy = nullptr;
    delete m_commandHistory;
    m_commandHistory = nullptr;
    m_parser = nullptr;

    if (m_core)
    {
        m_core->unregisterWindow();                                                   // the erase from + type * 0xc
        mediatorsByCore().erase(m_core);
    }
    if (SwgCuiChatWindow::getWindows(scene).empty())
        detachChatManagerReceivers(scene);                                            // the last window of the type: on both callbacks (and the icons are released)
    else if (SwgCuiChatWindowMediator *const root = findByCore(*SwgCuiChatWindow::getWindows(scene).front()))
        root->saveSettings();                                                         // the root window's vtable +0x14
    delete m_core;                                                                    // the remaining tabs (vtable dtor), the tab vector
    m_core = nullptr;
}

void SwgCuiChatWindowMediator::attachChatManagerReceivers(int sceneType)
{
    const int scene = clampSceneType(sceneType);
    if (s_receiversAttached[scene])
        return;
    if (!CuiChatManager::isInstalled())
    {
        CuiChatExternals::unimplemented("SwgCuiChatWindowMediator: CuiChatManager is not installed: the font size / key click callbacks are not attached");
        return;
    }
    CuiChatManager::getChatFontSizeCallback().attachReceiver(s_fontSizeReceivers[scene]);
    CuiChatManager::getChatBoxKeyClickCallback().attachReceiver(s_keyClickReceivers[scene]);
    s_receiversAttached[scene] = true;
}

void SwgCuiChatWindowMediator::detachChatManagerReceivers(int sceneType)
{
    const int scene = clampSceneType(sceneType);
    if (!s_receiversAttached[scene])
        return;
    s_receiversAttached[scene] = false;
    if (!CuiChatManager::isInstalled())
        return;
    CuiChatManager::getChatFontSizeCallback().detachReceiver(s_fontSizeReceivers[scene]);
    CuiChatManager::getChatBoxKeyClickCallback().detachReceiver(s_keyClickReceivers[scene]);
}

SwgCuiChatWindowMediator *SwgCuiChatWindowMediator::findByCore(const SwgCuiChatWindow &core)
{
    const std::map<const SwgCuiChatWindow *, SwgCuiChatWindowMediator *>::const_iterator it = mediatorsByCore().find(&core);
    return it != mediatorsByCore().end() ? it->second : nullptr;
}

void SwgCuiChatWindowMediator::getWindows(int sceneType, std::vector<SwgCuiChatWindowMediator *> &windows)
{
    windows.clear();
    const std::vector<SwgCuiChatWindow *> &cores = SwgCuiChatWindow::getWindows(clampSceneType(sceneType));
    for (size_t i = 0; i < cores.size(); ++i)
        if (SwgCuiChatWindowMediator *const window = findByCore(*cores[i]))
            windows.push_back(window);
}

bool SwgCuiChatWindowMediator::isRootWindow() const
{
    const std::vector<SwgCuiChatWindow *> &list = SwgCuiChatWindow::getWindows(clampSceneType(m_sceneType));
    return !list.empty() && list.front() == m_core;
}

bool SwgCuiChatWindowMediator::isCollapsed() const
{
    return m_collapsingPage && !m_collapsingPage->IsVisible();
}

CuiWorkspace *SwgCuiChatWindowMediator::getWorkspace()
{
    return dynamic_cast<CuiWorkspace *>(getContainingWorkspace());                    // +0x2c
}

void SwgCuiChatWindowMediator::getHistory(std::vector<Unicode::String> &lines) const
{
    lines = getInputHistory();
}

const std::vector<Unicode::String> &SwgCuiChatWindowMediator::getInputHistory() const
{
    if (m_console && m_commandHistory)
    {
        // CommandParserHistory keeps the newest line first; the "history" command prints the oldest first
        m_history.clear();
        const CommandParserHistory::HistoryList_t &list = m_commandHistory->getHistoryList();
        for (CommandParserHistory::HistoryList_t::const_reverse_iterator it = list.rbegin(); it != list.rend(); ++it)
            m_history.push_back(*it);
    }
    return m_history;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiChatWindowMediator::performActivate()
{
    setEnabled(true);
    updateInput(false, true, false);
    // then the IME: the UIManager locale (+0xf0) compared with "en" and Input's "IME" property; both hold: the IME manager is enabled (vtable +0x14 (1)).
    // The IME is out of this package's scope.
    if (m_input)
    {
        bool ime = false;
        m_input->GetPropertyBoolean(UILowerString("IME"), ime);
        if (ime)
            CuiChatExternals::unimplemented("SwgCuiChatWindowMediator::performActivate: the IME manager enable is not reconstructed");
    }
    if (m_console)
        CuiConsoleHelper::setActiveConsoleHelper(m_console);                          // 0xbc
}

void SwgCuiChatWindowMediator::performDeactivate()
{
    // the reset confirmation box keeps its slot (+0xd8 is not cleared): the window removes its closed callback and closes the box;
    // the popup's "tab_reset_defaults" then stays without effect in this window (as in the original)
    if (m_resetDefaultsBox && m_resetDefaultsBoxConnected)
    {
        m_callback.disconnect(m_resetDefaultsBox->getTransceiverClosed(), *this, &SwgCuiChatWindowMediator::onResetDefaultsClosed);
        m_resetDefaultsBoxConnected = false;
    }
    setEnabled(false);
    updateInput(false, true, false);
    if (m_resetDefaultsBox && !m_resetDefaultsBoxClosed)
    {
        m_resetDefaultsBoxClosed = true;
        m_resetDefaultsBox->closeMessageBox();
    }
    // the chat log flush (the pending chat log lines are written to the log file; a flush needs the manager's host)
    if (ChatLogManager::isInstalled() && ChatLogManager::hasHost())
        ChatLogManager::flush();
}

bool SwgCuiChatWindowMediator::getModalChat()                                           // CuiPreferences::getModalChat
{
    if (s_hooks.getModalChat)
        return s_hooks.getModalChat();
    CuiChatExternals::unimplemented("SwgCuiChatWindowMediator: CuiPreferences::getModalChat: the preference reads as false");
    return false;
}

void SwgCuiChatWindowMediator::updateInput(bool focusInput, bool force, bool movedWorkspace)
{
    if (!hasState(MS_active) || !getPage().IsVisible())                               // state 0x800, page +0x7c bit 0
        focusInput = false;
    else if (hasState(MS_maximized))                                                  // state 0x20
        focusInput = true;

    const bool takeKeyboard = !getModalChat() || force;
    CuiIoWin *const ioWin = CuiManager::getIoWin();
    const bool pointer = CuiManager::getPointerInputActive() && !(ioWin && ioWin->getRadialMenuActiveHack());      // CuiIoWin +0x34
    const bool modalChat = getModalChat();
    if (ioWin)
        ioWin->setProcessChatInput(!modalChat);                                       // CuiIoWin +0x28 = !getModalChat()
    setEnabled(pointer || focusInput);

    if (!m_input)
        return;
    if (!focusInput)
    {
        setKeyboardInputActive(false);
        if (UIPage *const parent = dynamic_cast<UIPage *>(m_input->GetParent()))
            parent->SelectChild(nullptr);                                             // vtable +0x48 (0)
        m_input->SetSelected(false);                                                  // vtable +0xa8 (0)
        if (movedWorkspace)
            if (CuiWorkspace *const workspace = getWorkspace())
                workspace->focusTopMediator(this);
    }
    else if (m_input->IsEnabled())                                                    // +0x7c bit 2
    {
        if (takeKeyboard)
        {
            m_input->SetGetsInput(true);
            m_input->SetFocus();
            setKeyboardInputActive(modalChat);
        }
        else
        {
            m_input->SetGetsInput(false);
            if (m_output)
                m_output->SetFocus();
        }
    }
}

// the collapsing half: the page shrinks to the persistent page (the sizes go into the properties "LastLocation" / "LastMinimumSize" / "LastSize")
void SwgCuiChatWindowMediator::collapse()
{
    if (m_collapsingPage)
        m_collapsingPage->SetVisible(false);
    if (m_buttonExpand)
        m_buttonExpand->SetVisible(true);
    if (m_buttonCollapse)
        m_buttonCollapse->SetVisible(false);
    if (!m_collapsingPage || !m_persistentPage)
        return;
    UIPage &page = getPage();
    const UIPoint persistentLocation = m_persistentPage->GetLocation();              // persistentPage +0x2c
    m_persistentPage->SetPropertyPoint(propLastLocation(), persistentLocation);
    page.SetPropertyPoint(propLastMinimumSize(), UIPoint(page.GetMinimumSize().x, page.GetMinimumSize().y));     // page +0x9c
    m_collapsingPage->SetPropertyPoint(propLastSize(), UIPoint(m_collapsingPage->GetSize().x, m_collapsingPage->GetSize().y));   // collapsingPage +0x34
    const long height = page.GetSize().y - persistentLocation.y;
    const UIPoint location(page.GetLocation().x, page.GetLocation().y + persistentLocation.y);
    page.SetMinimumSize(UISize(page.GetMinimumSize().x, height));
    page.SetMaximumSize(UISize(0x4000, height));
    page.SetHeight(height);                                                           // vtable +0x80
    page.Pack();                                                                      // vtable +0xec
    page.SetLocation(location, false);
    m_persistentPage->SetLocation(m_persistentPage->GetLocation().x, height - m_persistentPage->GetSize().y, false);
}

// the expanding half: the sizes come back from the properties
void SwgCuiChatWindowMediator::expand()
{
    if (m_collapsingPage)
        m_collapsingPage->SetVisible(true);
    if (m_buttonCollapse)
        m_buttonCollapse->SetVisible(true);
    if (m_buttonExpand)
        m_buttonExpand->SetVisible(false);
    if (!m_collapsingPage || !m_persistentPage)
        return;
    UIPage &page = getPage();
    UIPoint lastLocation(0, 0);
    UIPoint lastMinimumSize(0, 0);
    UIPoint lastSize(0, 0);
    m_persistentPage->GetPropertyPoint(propLastLocation(), lastLocation);
    page.GetPropertyPoint(propLastMinimumSize(), lastMinimumSize);
    m_collapsingPage->GetPropertyPoint(propLastSize(), lastSize);
    const long height = m_persistentPage->GetSize().y + lastLocation.y;
    UIPoint location(page.GetLocation().x, page.GetLocation().y + (page.GetSize().y - height));
    if (location.y < 0)
        location.y = 0;
    page.SetMaximumSize(UISize(0x4000, 0x4000));
    page.SetMinimumSize(UISize(lastMinimumSize.x, lastMinimumSize.y));
    page.SetHeight(height);                                                           // vtable +0x80
    page.Pack();                                                                      // vtable +0xec
    m_persistentPage->SetLocation(m_persistentPage->GetLocation().x, lastLocation.y, false);
    m_collapsingPage->SetLocation(m_persistentPage->GetLocation().x, 0, false);      // (the x of the persistent page)
    m_collapsingPage->SetHeight(lastSize.y);                                          // vtable +0x80
    page.SetLocation(location, false);
}

// Not an override of the original: SwgCuiChatWindow keeps the UIEventCallback default for OnButtonPressed.  The constructor removes
// the buttons' OnPress scripts; the collapse / expand reach the toggle through the chat window's CuiAction "chatCollapse".  This handler is the stand-in
// for the buttons' route and applies the halves of (collapse/expand above).
void SwgCuiChatWindowMediator::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonCollapse)
        collapse();
    else if (context == m_buttonExpand)
        expand();
}

void SwgCuiChatWindowMediator::startChatWithText(const Unicode::String &text)
{
    updateInput(true, true, false);
    if (!text.empty() && m_input)
    {
        m_input->SetLocalText(toUi(text));
        if (m_console)
            m_console->cursorGotoEnd(1);                                              // the caret to the end of the text
    }
}

// nothing outside a workspace (+0x2c); the page releases the mouse, then the collapsing page decides the half
void SwgCuiChatWindowMediator::toggleCollapse()
{
    if (!getContainingWorkspace())
        return;
    getPage().ReleaseMouseLock(UIPoint(0, 0));
    if (m_collapsingPage && m_collapsingPage->IsVisible())                            // +0x7c bit 0
        collapse();
    else
        expand();
}

// the tab after the active one, the first one after the last
void SwgCuiChatWindowMediator::selectNextTab()
{
    if (!m_tabs)
        return;
    const int active = static_cast<int>(m_tabs->GetActiveTab());
    const int count = static_cast<int>(m_tabs->GetTabCount());
    if (active >= 0 && active < count - 1)
        m_tabs->SetActiveTab(static_cast<long>(active + 1));
    else
        m_tabs->SetActiveTab(0);
}

// the tab before the active one, the last one before the first
void SwgCuiChatWindowMediator::selectPreviousTab()
{
    if (!m_tabs)
        return;
    int count = static_cast<int>(m_tabs->GetTabCount());
    if (count <= 0)
        return;
    int active = static_cast<int>(m_tabs->GetActiveTab());
    if (active < 1)
        active = count;
    m_tabs->SetActiveTab(static_cast<long>(active - 1));
}

// SwgCuiChatWindowAction::performAction.  Each console route is the helper's function followed by updateInput(true, true, false) (the command line keeps the
// keyboard), except chatEnter, which sends the line and gives the keyboard back (updateInput(false, true, false)).  chatTabEdit / New / Kill / Iconify / Maximize are answered
// false like the original's performAction does.
bool SwgCuiChatWindowMediator::performChatAction(const std::string &id, const Unicode::String &params)
{
    if (id == "chatTab")
    {
        // the parameter (trimmed of " \n\r\t") is the tab id (atoi)
        const std::string text = Unicode::wideToNarrow(Unicode::getTrim(params));
        selectTabByTabId(std::atoi(text.c_str()));
        return true;
    }
    if (id == "chatCollapse")
    {
        toggleCollapse();
        return true;
    }
    if (id == "chatTabNext")
    {
        selectNextTab();
        return true;
    }
    if (id == "chatTabPrev")
    {
        selectPreviousTab();
        return true;
    }
    if (m_console)
    {
        bool handled = true;
        bool keepKeyboard = true;
        if (id == "chatCursorHome")
            m_console->cursorGotoEnd(-1);
        else if (id == "chatCursorEnd")
            m_console->cursorGotoEnd(1);
        else if (id == "chatCursorLeft")
            m_console->cursorMove(-1, false);
        else if (id == "chatCursorRight")
            m_console->cursorMove(1, false);
        else if (id == "chatCursorLeftOneWord")
            m_console->cursorMove(-1, true);
        else if (id == "chatCursorRightOneWord")
            m_console->cursorMove(1, true);
        else if (id == "chatHistoryUp")
            m_console->historyTraverse(-1);
        else if (id == "chatHistoryDown")
            m_console->historyTraverse(1);
        else if (id == "chatCommandCompletion")
            m_console->commandComplete();
        else if (id == "chatDelete")
            m_console->performDeleteKey();
        else if (id == "chatBackspace")
            m_console->performBackspaceKey();
        else if (id == "chatEnter")
        {
            m_console->processCurrentInput(true);
            keepKeyboard = false;
        }
        else
            handled = false;
        if (handled)
        {
            updateInput(keepKeyboard, true, false);
            return true;
        }
    }
    if (id == "chatFontBigger")
    {
        stepAllFontSizes(1);
        return true;
    }
    if (id == "chatFontSmaller")
    {
        stepAllFontSizes(-1);
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiChatWindowMediator::scrollOutputToEnd()
{
    if (m_console)
    {
        m_console->scrollToBottom();
        return;
    }
    if (!m_output)
        return;
    UISize extent;
    m_output->GetScrollExtent(extent);
    const long y = extent.y - m_output->GetSize().y;
    m_output->ScrollToPoint(UIPoint(0, y > 0 ? y : 0));
}

void SwgCuiChatWindowMediator::appendOutput(const Unicode::String &text)
{
    if (!m_output)
        return;
    UIString all = m_output->GetLocalText();
    all += toUi(text);
    m_output->SetLocalText(all);
    scrollOutputToEnd();
}

void SwgCuiChatWindowMediator::refreshActiveTab()
{
    SwgCuiChatWindow::Tab *const tab = m_core ? m_core->getActiveTab() : nullptr;
    if (!tab)
    {
        // the static empty string (built on first use)
        if (m_console)
            m_console->setOutputText(Unicode::String());
        else if (m_output)
            m_output->SetLocalText(UIString());
        if (m_channelText)
            m_channelText->SetText(UIString());
    }
    else
    {
        if (m_console)
            m_console->setOutputText(tab->getText());
        else if (m_output)
            m_output->SetLocalText(toUi(tab->getText()));
        // the channel text: the tab's name (+0x54) after its last '.' (a named room "SWG.Galaxy.Planet.Room" shows "Room")
        Unicode::String name = tab->getName();
        if (!name.empty())
        {
            const size_t dot = name.rfind(static_cast<Unicode::unicode_char_t>('.'));
            if (dot != Unicode::String::npos)
                name = name.substr(dot + 1);
        }
        if (m_channelText)
            m_channelText->SetText(toUi(name));
        tab->setUnmodified(true);
        tab->clearCharactersCut();
        for (int i = 0; i < m_core->getTabCount(); ++i)
        {
            SwgCuiChatWindow::Tab *const other = m_core->getTab(i);
            if (other && other != tab)
                other->updateModifiedDifference(*tab, true);
        }
    }
    scrollOutputToEnd();
    updateParserChatRoom();
}

void SwgCuiChatWindowMediator::updateParserChatRoom()
{
    if (s_hooks.setChatRoomParserRoom)
        s_hooks.setChatRoomParserRoom(0);
    if (!m_strategy)
        return;
    m_strategy->setChatRoomId(0);
    m_strategy->setUseChatRoom(false);
    SwgCuiChatWindow::Tab *const tab = m_core ? m_core->getActiveTab() : nullptr;
    if (!tab)
        return;
    const int type = tab->getDefaultChannel().type;                                   // +0x14
    if (type != SwgCuiChatWindow::CT_chatRoom && type != SwgCuiChatWindow::CT_named)
    {
        // planet / group / guild: the room ids of the channel types; the chat room parser keeps no room
        std::function<uint32_t()> *getter = nullptr;
        if (type == SwgCuiChatWindow::CT_planet)
            getter = &s_hooks.getPlanetRoomId;
        else if (type == SwgCuiChatWindow::CT_group)
            getter = &s_hooks.getGroupRoomId;
        else if (type == SwgCuiChatWindow::CT_guild)
            getter = &s_hooks.getGuildRoomId;
        else
            return;
        uint32_t roomId = 0;
        if (*getter)
            roomId = (*getter)();
        else
            CuiChatExternals::unimplemented("SwgCuiChatWindowMediator::updateParserChatRoom: the CuiChatRoomManager planet / group / guild room ids are not bound");
        m_strategy->setUseChatRoom(true);
        m_strategy->setChatRoomId(roomId);
        if (s_hooks.setChatRoomParserRoom)
            s_hooks.setChatRoomParserRoom(0);
        return;
    }
    // a chat room / named room: the room of the channel name
    uint32_t roomId = 0;
    if (!s_hooks.findChatRoomId)
    {
        CuiChatExternals::unimplemented("SwgCuiChatWindowMediator::updateParserChatRoom: CuiChatRoomManager::findRoomNode is not bound");
        return;
    }
    if (s_hooks.findChatRoomId(tab->getDefaultChannel().getName(), roomId))
    {
        m_strategy->setUseChatRoom(true);
        m_strategy->setChatRoomId(roomId);                                            // node +0xc
        if (s_hooks.setChatRoomParserRoom)
            s_hooks.setChatRoomParserRoom(roomId);
    }
}

// 's: the icons are null in this build
void SwgCuiChatWindowMediator::setTabIconAndColor(int index, bool modified)
{
    if (!m_tabs)
        return;
    m_tabs->SetButtonIcon(index, nullptr);
    m_tabs->SetButtonIconColor(index, modified ? kTabColorUnseen : kTabColorSeen);
}

void SwgCuiChatWindowMediator::Notify(UINotificationServer *notifyingObject, UIBaseObject *, UINotification::Code)
{
    SwgCuiChatWindow::Tab *const tab = dynamic_cast<SwgCuiChatWindow::Tab *>(notifyingObject);
    if (!tab)
    {
        Warning("Bad notification");
        return;
    }
    // the index of the tab in the vector (std::find; the end index when absent)
    int index = m_core->getTabCount();
    for (int i = 0; i < m_core->getTabCount(); ++i)
        if (m_core->getTab(i) == tab)
        {
            index = i;
            break;
        }
    SwgCuiChatWindow::Tab *const active = m_core->getActiveTab();
    if (!active)
    {
        Warning("Bad state");
        return;
    }
    const bool stillModified = tab->updateModifiedDifference(*active, false);
    setTabIconAndColor(index, stillModified);
    if (stillModified)
        saveSettings();                                                               // vtable +0x14 of the window
    if (m_tabs)
        m_tabs->SetButtonText(index, toUi(tab->getName()));                            // tabs, index, tab + 0x54
    if (tab == active)
    {
        // the active tab: its text is shown in the output; a scrolled back output keeps its place minus the characters the tab cut from its top
        if (m_console)
        {
            bool atEnd = false;
            const int scrolled = m_console->getScrolledToCharacter(atEnd);
            const int cut = tab->getCharactersCut();                                 // +0x74
            m_console->setOutputText(tab->getText());
            if (!atEnd)
                m_console->scrollToCharacter(scrolled - cut);
            else
                m_console->scrollToBottom();
        }
        else
        {
            if (m_output)
                m_output->SetLocalText(toUi(tab->getText()));
            scrollOutputToEnd();
        }
    }
    tab->clearCharactersCut();
    updateParserChatRoom();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiChatWindowMediator::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    // The two network messages arrive packed (GameNetworkMessage, getByteStream) and are unpacked here; the reconstructed
    // GameNetworkMessage is not a MessageBase, so the dispatcher hands them over in a GameMessageEnvelope
    if (message.isType("ConGenericMessage"))
    {
        if (!m_consoleEnabled)                                                         // +0xc0
            return;
        if (const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const ConGenericMessage generic(ri);
            m_core->appendTextToDefaultChannel(Unicode::narrowToWide(generic.getMessage()));
        }
    }
    else if (message.isType("CuiIoWin::Messages::POINTER_INPUT_ACTIVE"))
        updateInput(false, true, false);
    else if (message.isType(CuiSpatialChatManager::Messages::CHAT_RECEIVED))
    {
        if (const CuiSpatialChatManager::Messages::ChatReceived *const chat = dynamic_cast<const CuiSpatialChatManager::Messages::ChatReceived *>(&message))
            m_core->onSpatialChatReceived(chat->getValue());
    }
    else if (message.isType("ExecuteConsoleCommand"))
    {
        if (const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const ExecuteConsoleCommand execute(ri);
            // the console helper takes the command; a window without a helper parses it through the strategy
            if (m_console)
            {
                std::set<Unicode::String> recursion;
                m_console->processInput(Unicode::narrowToWide(execute.getCommand()), recursion, false);
            }
            else
            {
                Unicode::String result;
                if (m_strategy)
                    m_strategy->parse(Unicode::narrowToWide(execute.getCommand()), result);
                if (!result.empty())
                    m_core->appendTextToCurrentTab(result);
            }
        }
    }
}

// the CuiDragInfo test of OnMessage's DragOver / DragEnd cases: a command drag (type 2) with a command value whose command string starts with "/ui action chatTab "; the tab id is
// the command value truncated to an integer
bool SwgCuiChatWindowMediator::readChatTabDrag(const UIWidget &dragged, int &tabId) const
{
    if (!s_hooks.readDragInfo)
    {
        CuiChatExternals::unimplemented("SwgCuiChatWindowMediator::OnMessage: CuiDragInfo is not bound: chat tabs cannot be dragged");
        return false;
    }
    int type = 0;
    std::string cmdStr;
    float value = 0.0f;
    bool valueValid = false;
    s_hooks.readDragInfo(dragged, type, cmdStr, value, valueValid);
    if (type != 2 || !valueValid)                                                      // +0x38 == 2 (Command), +0x40
        return false;
    const std::string &prefix = chatTabCommandPrefix();
    if (cmdStr.size() < prefix.size() || cmdStr.compare(0, prefix.size(), prefix) != 0)    // compare(0, prefix) == 0
        return false;
    tabId = static_cast<int>(value);                                                   // __ftol
    return true;
}

bool SwgCuiChatWindowMediator::OnMessage(UIWidget *context, const UIMessage &msg)
{
    // control + wheel over the output: the output font size steps by -wheel
    if (msg.Type == UIMessage::MouseWheel && context == m_output && (msg.Modifiers.LeftControl || msg.Modifiers.RightControl))   // 0x15, +6 / +7
    {
        stepFontSize(-static_cast<int>(msg.Data));                                     // movsx +0x10
        return false;
    }
    switch (msg.Type)
    {
    case UIMessage::DragStart:                                                        // 0x19
        // a tab button of a torn-off window that has only this tab: the window goes half as opaque as the workspace's disabled windows (CuiWorkspace +0x38 * 0.5f)
        if (context && m_tabs && context->GetParent() == m_tabs && context->IsA(TUIButton))
        {
            const std::vector<SwgCuiChatWindow *> &list = SwgCuiChatWindow::getWindows(clampSceneType(m_sceneType));
            if (!list.empty() && list.front() != m_core && m_core->getTabCount() == 1)
                if (CuiWorkspace *const workspace = getWorkspace())
                    getPage().SetOpacity(workspace->getOpacityDisabled() * 0.5f);     // fld +0x38, fmul 0.5f, fstp page +0x1c
        }
        return true;
    case UIMessage::DragOver:                                                         // 0x1c: a dragged chat tab may drop here only when this window does not hold it
        {
            if (!msg.DragObject || !context)                                           // +0x20
                return true;
            int type = 0;
            std::string cmdStr;
            float value = 0.0f;
            bool valueValid = false;
            if (!s_hooks.readDragInfo)
            {
                CuiChatExternals::unimplemented("SwgCuiChatWindowMediator::OnMessage: CuiDragInfo is not bound: chat tabs cannot be dragged");
                return true;
            }
            s_hooks.readDragInfo(*msg.DragObject, type, cmdStr, value, valueValid);
            if (type != 2)                                                             // +0x38 == 2
                return true;
            context->SetDropFlagOk(false);
            int tabId = 0;
            if (!readChatTabDrag(*msg.DragObject, tabId))
                return true;
            context->SetDropFlagOk(m_core->findChatTabByTabId(tabId) < 0);
            return false;
        }
    case UIMessage::DragCancel:                                                       // 0x1b: a tab of this window: the workspace restores the opacities
        if (msg.DragSource && m_tabs && (msg.DragSource == m_tabs || msg.DragSource->GetParent() == m_tabs))      // +0x1c
            if (CuiWorkspace *const workspace = getWorkspace())
                workspace->updateOpacities(workspace->getOpacityEnabled(), workspace->getOpacityDisabled());
        return true;
    case UIMessage::DragEnd:                                                          // 0x1a
        {
            if (!msg.DragSource)
                return false;
            if (m_tabs && (msg.DragSource == m_tabs || msg.DragSource->GetParent() == m_tabs))
            {
                // a tab of this window dropped back on it
                if (CuiWorkspace *const workspace = getWorkspace())
                    workspace->updateOpacities(workspace->getOpacityEnabled(), workspace->getOpacityDisabled());
                return true;
            }
            if (!msg.DragObject)
                return true;
            int tabId = 0;
            if (!readChatTabDrag(*msg.DragObject, tabId))
                return true;
            // a tab of another window: a copy joins this window, the original leaves the window it came from
            SwgCuiChatWindow *sourceCore = nullptr;
            int sourceIndex = 0;
            SwgCuiChatWindow::Tab *const tab = SwgCuiChatWindow::staticFindChatTabByTabId(tabId, sourceCore, sourceIndex);
            if (!tab)
            {
                Warning("Tab went away");
                return false;
            }
            SwgCuiChatWindow::Tab *const copy = new SwgCuiChatWindow::Tab(*tab);
            copy->setTabId(tab->getTabId());
            addTab(*copy);
            SwgCuiChatWindowMediator *const source = sourceCore ? findByCore(*sourceCore) : nullptr;
            if (source)
            {
                delete source->removeTab(sourceIndex);
                source->refreshActiveTab();
            }
            return false;
        }
    case UIMessage::ContextRequest:                                                   // 0x16: the tab popup menu over the strip or one of its buttons
        {
            if (!m_tabs || (context != m_tabs && (!context || context->GetParent() != m_tabs)))
                return true;
            UIPage &page = getPage();
            UIPopupMenu *const popup = new UIPopupMenu(&page);                         // operator new(0x178)
            UIBaseObject *popupStyle = nullptr;                                        // UIWidget::FindPopupStyle (the page or its nearest parent widget)
            for (const UIWidget *w = &page; w && !popupStyle; w = w->GetParentWidget())
                popupStyle = w->GetPopupStyle();
            popup->SetStyle(static_cast<UIPopupMenuStyle *>(popupStyle));
            popup->AddItem(kItemTabAdd, toUi(CuiChatHost::get().localize(menuTabAdd())));
            popup->AddItem(kItemTabChannelJoin, toUi(CuiChatHost::get().localize(menuJoinChannel())));
            popup->AddItem(kItemFont, toUi(CuiChatHost::get().localize(menuFontSize())));
            popup->AddItem(kItemTabResetDefaults, toUi(CuiChatHost::get().localize(menuResetDefaults())));
            const bool overTab = context->GetParent() == m_tabs;
            if (overTab)
            {
                popup->AddItem(kItemTabClone, toUi(CuiChatHost::get().localize(menuTabClone())));
                popup->AddItem(kItemTabDelete, toUi(CuiChatHost::get().localize(menuTabDelete())));
                popup->AddItem(kItemTabChannels, toUi(CuiChatHost::get().localize(menuTabChannels())));
            }
            // world location + mouse + UIPoint::one
            const UIPoint world = context->GetWorldLocation();
            popup->SetLocation(UIPoint(world.x + msg.MouseCoords.x + UIPoint::one.x, world.y + msg.MouseCoords.y + UIPoint::one.y), false);
            popup->SetPopupLocation(popup->GetLocation());
            popup->AddCallback(this);
            UIMenuContext::PushContextWidget(popup, 0, true);
            m_popupTabIndex = -1;                                                      // +0xd4
            if (overTab)
                if (UIButton *const button = dynamic_cast<UIButton *>(context))
                    m_popupTabIndex = static_cast<int>(m_tabs->FindTabIndex(*button));
            return false;
        }
    case UIMessage::LeftMouseDoubleClick:                                             // 0xb on the tab strip: the tab under the mouse opens the tab editor
        if (context && context == m_tabs)
        {
            const long index = m_tabs->GetTabFromPoint(msg.MouseCoords);
            if (index >= 0)
                openTabEditor(static_cast<int>(index));
            return false;
        }
        return true;
    case UIMessage::KeyDown:                                                          // 1
        if (context == &getPage())
        {
            if (msg.Keystroke == UIMessage::Escape)
            {
                if (getPage().IsEnabled() && m_input && m_input->IsSelected())       // page +0x7c bit 2, Input +0x7c bit 3
                {
                    updateInput(false, true, false);
                    return false;
                }
            }
            else if (msg.Keystroke == UIMessage::Enter && getPage().IsEnabled())
            {
                // CuiConsoleHelper(helper, 1), then updateInput(0, 1, 0).  The helper's own page callback has taken the typed line already (this window runs it
                // without eating Enter); this call is the original's second look, and the focus goes back to the world
                if (m_console)
                    m_console->processCurrentInput(true);
                else
                    CuiChatExternals::unimplemented("SwgCuiChatWindowMediator::OnMessage: the page has no Input / Output, so there is no console helper");
                updateInput(false, true, false);
                return false;
            }
            return true;
        }
        // The Enter that reaches the Input box itself (the helper's page callback sees it first): the helper takes the line (CuiConsoleHelper::OnMessage: SetFocus, then
        // processCurrentInput); a window without a helper uses the stand-in below.  Not part.
        if (context == m_input && msg.Keystroke == UIMessage::Enter)
        {
            if (m_console)
                m_console->processCurrentInput(true);
            else
                submitInput();
            return false;
        }
        return true;
    default:
        return true;
    }
}

void SwgCuiChatWindowMediator::OnTabbedPaneChanged(UIWidget *context)
{
    if (context == m_tabs)
        refreshActiveTab();
}

void SwgCuiChatWindowMediator::OnPopupMenuSelection(UIWidget *context)
{
    if (!context || !context->IsA(TUIPopupMenu))                                       // vtable [0](0x1a)
        return;
    UIPopupMenu *const popup = static_cast<UIPopupMenu *>(context);
    const int index = m_popupTabIndex;                                                 // +0xd4
    m_popupTabIndex = -1;
    const std::string &selection = popup->GetSelectedName();                          // popup +0x13c
    if (selection == kItemTabClone)
    {
        if (index >= 0)
            moveTab(index, UIPoint(0, 0), false);                                      // this, index, UIPoint::zero, 0
        return;
    }
    if (selection == kItemTabDelete)
    {
        if (index >= 0)
        {
            delete removeTab(index);
            refreshActiveTab();
        }
        return;
    }
    if (selection == kItemTabChannels)
    {
        if (index >= 0)
            openTabEditor(index);
        return;
    }
    if (selection == kItemTabChannelJoin)
    {
        if (s_hooks.performAction)
            s_hooks.performAction(kActionChatRoomBrowser, Unicode::String());
        else
            CuiChatExternals::unimplemented("SwgCuiChatWindowMediator::OnPopupMenuSelection: CuiActionManager::performAction is not bound (chatRoomBrowser)");
        return;
    }
    if (selection == kItemTabAdd)
    {
        // the new tab shows no channel, its TEXT is "New Tab" (appends the text)
        addTab(SwgCuiChatWindow::ChannelId(SwgCuiChatWindow::CT_none), Unicode::narrowToWide("New Tab"));
        return;
    }
    if (selection == kItemFont)
    {
        CuiWorkspace *const workspace = getWorkspace();                               // 0x2c (uses its page +0x18)
        if (!workspace || !m_output)
            return;
        CuiFontSizer *const sizer = CuiFontSizer::createInto(workspace->getPage());
        if (!sizer)
            return;
        sizer->setTarget(m_output, ConfigClientUserInterfaceChat::getChatWindowFontSizes());
        workspace->addMediator(*sizer);
        workspace->positionMediator(*sizer);
        sizer->activate();
        workspace->focusMediator(*sizer, true);
        return;
    }
    if (selection == kItemTabResetDefaults && !m_resetDefaultsBox)                    // +0xd8 == 0
    {
        m_resetDefaultsBox = CuiMessageBox::createYesNoBox(toUi(CuiChatHost::get().localize(confirmResetDefaults())), nullptr, true);
        if (m_resetDefaultsBox)
        {
            m_resetDefaultsBoxConnected = true;
            m_resetDefaultsBoxClosed = false;
            m_callback.connect(m_resetDefaultsBox->getTransceiverClosed(), *this, &SwgCuiChatWindowMediator::onResetDefaultsClosed);
        }
    }
}

// the box closed; OK / Yes (completion 1 or 4): every tab goes and the default tabs come back with the localized "recreated" note
void SwgCuiChatWindowMediator::onResetDefaultsClosed(const CuiMessageBox &box)
{
    if (&box != m_resetDefaultsBox)                                                    // +0xd8
        return;
    m_callback.disconnect(m_resetDefaultsBox->getTransceiverClosed(), *this, &SwgCuiChatWindowMediator::onResetDefaultsClosed);   // the callback leaves the +0xc8 list
    m_resetDefaultsBoxConnected = false;
    m_resetDefaultsBox = nullptr;
    if (!box.completedAffirmative())                                                   // +0x2c == 4 || == 1
        return;
    for (int n = m_core->getTabCount(); n != 0; --n)
        delete removeTab(0);
    createDefaultTabs(true);
}

void SwgCuiChatWindowMediator::submitInput()
{
    if (!m_input || !m_strategy)
        return;
    const Unicode::String line = fromUi(m_input->GetLocalText());
    m_input->SetLocalText(UIString());
    if (line.empty())
        return;
    m_history.push_back(line);
    if (m_history.size() > 100)
        m_history.erase(m_history.begin());
    Unicode::String result;
    m_strategy->parse(line, result);                                                   // through the console helper
    if (!result.empty())
    {
        result.push_back(static_cast<Unicode::unicode_char_t>('\n'));
        m_core->appendTextToCurrentTab(result);                                        // the answer of the parser goes to the window
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the rows of the scene's table; with `localizeNames` every new tab starts with "<chat_tab_default_recreated> <channel display name>"
void SwgCuiChatWindowMediator::createDefaultTabs(bool localizeNames)
{
    const int rows = m_sceneType != 1 ? 4 : 2;
    for (int row = 0; row < rows; ++row)
    {
        const int *const channels = m_sceneType != 1 ? kGroundTabs[row] : kSpaceTabs[row];
        const SwgCuiChatWindow::ChannelId defaultChannel(static_cast<SwgCuiChatWindow::ChannelType>(channels[0]));
        Unicode::String text;
        if (localizeNames)
        {
            text = CuiChatHost::get().localize(tabDefaultRecreated());
            text.append(1, static_cast<Unicode::unicode_char_t>(' '));
            text += defaultChannel.getDisplayName();                                   // the channel's +0x1c
        }
        SwgCuiChatWindow::Tab *const tab = m_core->addTab(defaultChannel, text);
        for (int i = 1; i < 6; ++i)
        {
            if (channels[i] == 0)
                break;
            tab->addChannel(SwgCuiChatWindow::ChannelId(static_cast<SwgCuiChatWindow::ChannelType>(channels[i])));
        }
    }
}

SwgCuiChatWindow::Tab *SwgCuiChatWindowMediator::addTab(const SwgCuiChatWindow::ChannelId &id, const Unicode::String &text)
{
    return m_core->addTab(id, text);
}

void SwgCuiChatWindowMediator::addTab(SwgCuiChatWindow::Tab &tab)
{
    m_core->addTab(tab);
}

SwgCuiChatWindow::Tab *SwgCuiChatWindowMediator::removeTab(int index)
{
    SwgCuiChatWindow::Tab *const tab = m_core->takeTab(index);                         // the vector and Pane::tabRemoved
    if (!tab)
        Warning("No tab to remove there.");
    if (!isRootWindow() && m_core->getTabCount() == 0)
        deactivate();
    saveSettings();                                                                    // vtable +0x14
    return tab;
}

void SwgCuiChatWindowMediator::openTabEditor(int index)
{
    SwgCuiChatWindow::Tab *const tab = m_core->getTab(index);
    if (!tab)
    {
        Warning("No tab");
        return;
    }
    if (s_hooks.openTabEditor)
        s_hooks.openTabEditor(*this, *tab);
    else
        CuiChatExternals::unimplemented("SwgCuiChatWindowMediator::openTabEditor: SwgCuiChatWindow::TabEditor (chat/screens) is not bound");
}

// the edited copy goes back into the tab of the same id when this window holds it
void SwgCuiChatWindowMediator::onTabEditorChangeCompleted(const SwgCuiChatWindow::Tab &edited)
{
    SwgCuiChatWindow *core = nullptr;
    int index = 0;
    SwgCuiChatWindow::Tab *const tab = SwgCuiChatWindow::staticFindChatTabByTabId(edited.getTabId(), core, index);
    if (tab && core == m_core)
        tab->copy(edited, false);
    saveSettings();                                                                    // vtable +0x14
}

bool SwgCuiChatWindowMediator::selectTabByTabId(int tabId)
{
    SwgCuiChatWindow *core = nullptr;
    int index = 0;
    SwgCuiChatWindow::Tab *const tab = SwgCuiChatWindow::staticFindChatTabByTabId(tabId, core, index);
    if (!tab || !core)
        return false;
    core->setActiveTab(index);
    if (SwgCuiChatWindowMediator *const window = findByCore(*core))
        if (CuiWorkspaceHost *const workspace = window->getContainingWorkspace())      // +0x2c
            workspace->focusMediator(*window, true);
    return true;
}

SwgCuiChatWindowMediator *SwgCuiChatWindowMediator::createNewWindow(int tabId, bool activate)
{
    CuiWorkspace *const workspace = getWorkspace();                                    // +0x2c
    UIPage *const page = dynamic_cast<UIPage *>(getPage().DuplicateObject());          // vtable +0x6c (UIBaseObject -> UIPage)
    if (!page)
        return nullptr;
    page->SetParent(getPage().GetParent());
    page->Link();                                                                      // vtable +0x68
    SwgCuiChatWindowMediator *const window = new SwgCuiChatWindowMediator(*page, m_sceneType, false, tabId);     // operator new(0xe8); the constructor gets (page, +0xe4, 0, tabId)
    page->SetParent(nullptr);
    if (activate)
    {
        window->activate();
        if (workspace)
        {
            workspace->addMediator(*window);
            page->Link();
            page->Pack();                                                              // vtable +0xec
            workspace->focusMediator(*window, true);
        }
    }
    window->setSettingsAutoSizeLocation(true, true);
    return window;
}

SwgCuiChatWindowMediator *SwgCuiChatWindowMediator::moveTab(int index, const UIPoint &location, bool newWindow)
{
    SwgCuiChatWindowMediator *target = this;
    if (newWindow)
    {
        target = createNewWindow(0, true);
        if (!target)
            return nullptr;
        // this window hides while the new one is placed when it gives away its only tab
        const bool onlyTab = m_core->getTabCount() == 1;
        if (onlyTab)
            getPage().SetVisible(false);                                               // vtable +0xb4(0)
        if (CuiWorkspace *const workspace = getWorkspace())
            workspace->positionMediator(*target, location, true);                      // workspace, target, location, 1
        if (onlyTab)
            getPage().SetVisible(true);
    }
    SwgCuiChatWindow::Tab *const tab = m_core->getTab(index);
    if (!tab)
        Warning("No tab in clone");
    else
    {
        SwgCuiChatWindow::Tab *const copy = new SwgCuiChatWindow::Tab(*tab);
        copy->setTabId(tab->getTabId());
        target->addTab(*copy);
        if (target != this)
        {
            delete removeTab(index);
            refreshActiveTab();
        }
    }
    saveSettings();                                                                    // vtable +0x14
    return target;
}

bool SwgCuiChatWindowMediator::dropTabIntoWorld(const UIPoint &location, int tabId)
{
    std::vector<SwgCuiChatWindowMediator *> windows;
    getWindows(CuiChatHost::get().isSpaceScene() ? 1 : 0, windows);
    for (size_t i = 0; i < windows.size(); ++i)
    {
        const int index = windows[i]->m_core->findChatTabByTabId(tabId);
        if (index >= 0)
        {
            windows[i]->moveTab(index, location, true);                                // window, index, location, 1
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiChatWindowMediator::stepFontSize(int delta)
{
    if (!m_output)
        return;
    const ConfigClientUserInterfaceChat::IntVector &sizes = ConfigClientUserInterfaceChat::getChatWindowFontSizes();
    int index = 0;
    m_output->GetPropertyInteger(CuiFontSizer::Properties::FontIndex(), index);
    index += delta;
    index = std::min(index, static_cast<int>(sizes.size()) - 1);
    index = std::max(index, 0);
    int size = 0;
    UITextStyle *const style = CuiFontSizer::findTextStyle(*m_output, sizes, std::string(), index, size);     // an empty prefix: from Output's style
    if (!style)
        return;
    bool atEnd = false;
    const int scrolled = m_console ? m_console->getScrolledToCharacter(atEnd) : 0;
    m_output->SetTextStyle(style);
    m_output->SetPropertyInteger(CuiFontSizer::Properties::FontIndex(), index);
    m_output->SetPropertyInteger(CuiFontSizer::Properties::FontSize(), size);
    if (isRootWindow())
        CuiChatManager::setChatWindowFontSizeDefaultIndex(index);
    if (!m_console)
        return;
    if (!atEnd)
        m_console->scrollToCharacter(scrolled);
    else
        m_console->scrollToBottom();
}

// every window of the current scene type
void SwgCuiChatWindowMediator::stepAllFontSizes(int delta)
{
    std::vector<SwgCuiChatWindowMediator *> windows;
    getWindows(CuiChatHost::get().isSpaceScene() ? 1 : 0, windows);
    for (size_t i = 0; i < windows.size(); ++i)
        windows[i]->stepFontSize(delta);
}

// the root window of the current scene type takes the default size (CuiChatManager)
void SwgCuiChatWindowMediator::resetDefaultFontSize()
{
    std::vector<SwgCuiChatWindowMediator *> windows;
    getWindows(CuiChatHost::get().isSpaceScene() ? 1 : 0, windows);
    if (windows.empty() || !windows.front()->m_output)
        return;
    UIText &output = *windows.front()->m_output;                                       // +0x9c
    int size = 0;
    UITextStyle *const style = CuiFontSizer::findTextStyle(output, ConfigClientUserInterfaceChat::getChatWindowFontSizes(), std::string(),
                                                           CuiChatManager::getChatWindowFontSizeDefaultIndex(), size);
    if (!style)
    {
        Warning("SwgCuiChatWindow tried to default text style to null");
        return;
    }
    output.SetTextStyle(style);
    output.SetPropertyInteger(CuiFontSizer::Properties::FontIndex(), CuiChatManager::getChatWindowFontSizeDefaultIndex());     // the index, then the size
    output.SetPropertyInteger(CuiFontSizer::Properties::FontSize(), size);
}

// the root window's Input clicks on keys as CuiChatManager says (UITextbox::SetKeyClickOn)
void SwgCuiChatWindowMediator::updateKeyClick()
{
    std::vector<SwgCuiChatWindowMediator *> windows;
    getWindows(CuiChatHost::get().isSpaceScene() ? 1 : 0, windows);
    if (windows.empty() || !windows.front()->m_input)
        return;
    windows.front()->m_input->SetKeyClickOn(CuiChatManager::getChatBoxKeyClick());
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiChatWindowMediator::onConsoleOutputGenerated(const CuiConsoleHelperOutputGenerated &output)
{
    if (&output.helper == m_console)                                                   // payload +0 == +0xbc
    {
        m_core->appendTextToCurrentTab(output.str);
        output.processed = true;                                                       // payload +8
    }
}

void SwgCuiChatWindowMediator::onCommandParserRequest(const std::string &command)
{
    if ((CuiChatHost::get().isSpaceScene() ? 1 : 0) != m_sceneType || command.empty())
        return;
    if (!m_console)
        return;
    std::set<Unicode::String> recursion;
    m_console->processInput(Unicode::utf8ToWide(command), recursion, false);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the root window also keeps the ids of the torn-off windows of its scene type; every window keeps its tabs and the active tab
void SwgCuiChatWindowMediator::saveSettings() const
{
    if (m_loadingSettings)                                                             // +0xe0
        return;
    CuiMediator::saveSettings();
    CuiChatHost &host = CuiChatHost::get();
    const std::string &owner = getMediatorDebugName();                                 // +4
    const std::vector<SwgCuiChatWindow *> &list = SwgCuiChatWindow::getWindows(clampSceneType(m_sceneType));
    if (!list.empty() && list.front() == m_core)
    {
        const int tornOff = static_cast<int>(list.size()) - 1;
        host.settingsSaveInteger(owner, kSettingNumWindowsTurnOff, tornOff);
        for (int i = 0; i < tornOff; ++i)
        {
            const SwgCuiChatWindowMediator *const window = findByCore(*list[static_cast<size_t>(i) + 1]);
            char key[0x80];
            std::snprintf(key, sizeof(key), "%s_%d_%s", kSettingTornOffPrefix, i, kSettingTornOffIndex);
            host.settingsSaveInteger(owner, key, window ? window->m_tabId : 0);        // +0xdc
        }
    }
    const int count = m_core->getTabCount();
    host.settingsSaveInteger(owner, kSettingTabCount, count);
    for (int i = 0; i < count; ++i)
        m_core->getTab(i)->saveTabSettings(owner, i);
    host.settingsSaveInteger(owner, kSettingActiveTab, m_tabs ? static_cast<int>(m_tabs->GetActiveTab()) : 0);     // tabs +0x134
}

void SwgCuiChatWindowMediator::loadSettings()
{
    m_loadingSettings = true;                                                          // +0xe0
    CuiMediator::loadSettings();
    CuiChatHost &host = CuiChatHost::get();
    const std::string owner = getMediatorDebugName();
    if (isRootWindow())
    {
        int tornOff = 0;
        if (host.settingsLoadInteger(owner, kSettingNumWindowsTurnOff, tornOff))
            for (int i = 0; i < tornOff; ++i)
            {
                char key[0x80];
                std::snprintf(key, sizeof(key), "%s_%d_%s", kSettingTornOffPrefix, i, kSettingTornOffIndex);
                int windowId = 0;
                if (host.settingsLoadInteger(owner, key, windowId))
                {
                    if (SwgCuiChatWindowMediator *const window = createNewWindow(windowId, false))
                        window->openNextFrame();
                }
                else
                    Warning("");
            }
    }
    int count = m_core->getTabCount();
    if (host.settingsLoadInteger(owner, kSettingTabCount, count))
    {
        while (m_core->getTabCount() > 0)
            delete removeTab(0);
        for (int i = 0; i < count; ++i)
        {
            SwgCuiChatWindow::Tab *const tab = new SwgCuiChatWindow::Tab;
            tab->loadTabSettings(owner, i);
            addTab(*tab);
        }
    }
    int active = 0;
    if (host.settingsLoadInteger(owner, kSettingActiveTab, active) && m_tabs)
        m_tabs->SetActiveTab(std::max(active, 0));
    refreshActiveTab();
    m_loadingSettings = false;
    getPage().ForcePackChildren();
    if (m_console)
        m_console->scrollToBottom();
}

void SwgCuiChatWindowMediator::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
}
