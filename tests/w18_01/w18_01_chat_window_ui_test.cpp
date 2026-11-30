// w18_01_chat_window_ui_test -- the widget side of the chat window driven like the game drives it.
//
//   * the tab drag through UIManager::ProcessMessage (mouse down on a tab button, the move past the drag threshold, the moves over the target, the release):
//       - a tab dropped into the world (the HUD page): SwgCuiHud::OnMessage DragEnd -> the chat tab branch of the world drop (SwgCuiHudServices readChatTabDrag /
//         dropChatTabIntoWorld, bound by SwgCuiChatWindowBindings) -> SwgCuiChatWindow: a second (torn-off) window holds the tab;
//       - the tab of the torn-off window dropped on the root window's output: OnMessage DragOver (0x1c: the drop flag is set only when the window does not hold the tab)
//         and DragEnd (0x1a: a copy joins the window, the original leaves the other one, which deactivates without tabs);
//   * the tab popup menu (OnMessage 0x16 -> OnPopupMenuSelection): the items over the strip and over a tab, clone, delete, add ("New Tab"), channels and a double
//     click (the tab editor hook), join (the chatRoomBrowser action), reset defaults (the yes / no box on a synthetic "/MsgBox" page: Yes recreates the default tabs
//     with the localized "recreated" text, No keeps the tabs);
//   * the settings: the root window saves the torn-off window ids, the tab count, every tab and the active tab; a new root window loads them back;
//   * the chat actions chatTab and chatTabNext / chatTabPrev, the Notify of a tab that got text while not shown.
#include "TestHarness.h"
#include "ChatTestSupport.h"
#include "W1801Support.h"

#include "CuiMediator.h"
#include "CuiMediatorHost.h"
#include "CuiMessageBox.h"
#include "CuiWorkspace.h"
#include "Fatal.h"
#include "NetworkId.h"
#include "PerThreadData.h"
#include "DataTableManager.h"
#include "SwgCuiChatWindowBindings.h"
#include "SwgCuiChatWindowMediator.h"
#include "SwgCuiHud.h"
#include "SwgCuiHudServices.h"
#include "UIButtonStyle.h"
#include "UIComposite.h"
#include "UIImage.h"
#include "UIManager.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPopupMenu.h"
#include "UIPopupMenuStyle.h"
#include "UIScrollbar.h"
#include "UITabbedPaneStyle.h"
#include "WorldDropHost.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace W1801;

namespace
{
    typedef SwgCuiChatWindow::ChannelId ChannelId;
    typedef SwgCuiChatWindow::Tab Tab;

    void silentReport(int, const char *) {}
    void fatalHook(const char *text) { std::printf("FATAL: %s\n", text); }

    class UiLoader : public UILoader
    {
    public:
        UiLoader()
        {
            AddToken("Data", &m_data);
            AddToken("Text", &m_text);
            AddToken("Textbox", &m_textbox);
            AddToken("Button", &m_button);
            AddToken("TabbedPane", &m_tabs);
            AddToken("DataSource", &m_source);
            AddToken("Image", &m_image);
            AddToken("Composite", &m_composite);
            AddToken("Scrollbar", &m_scrollbar);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UITextbox> m_textbox;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UITabbedPane> m_tabs;
        UIStandardLoader<UIDataSource> m_source;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<UIComposite> m_composite;
        UIStandardLoader<UIScrollbar> m_scrollbar;
    };

    // the HUD page (it accepts command drags, like the GroundHUD page) holding the chat window (the CodeData names of the real page; as in ui_ground_hud_chat_window.inc the
    // window page accepts command drags and the output passes drops on to it, DropToParent), and the message box template "/MsgBox" (the widgets CuiMessageBox looks up)
    const char *const kDoc =
        "<Page Name='top' Size='1000,700'>"
        "<Page Name='hud' Size='1000,700' DragAccepts='Command'>"
        "<Data Name='CodeData' reticleImage='reticle' selectionBoxPage='box'/>"
        "<Image Name='reticle' Size='32,32' GetsInput='false'/><Page Name='box' Size='40,40' GetsInput='false'/>"
        "<Page Name='chat' Size='400,200' Location='10,480' DragAccepts='Command'>"
        "<Data Name='CodeData' Input='persistent.Input' Output='collapsing.Output' Tabs='collapsing.tabs' buttonCollapse='persistent.buttonCollapse' "
        "buttonExpand='persistent.buttonExpand' textChannel='persistent.textChannel' collapsingPage='collapsing' persistentPage='persistent'/>"
        "<Page Name='collapsing' Size='400,170' DropToParent='true'>"
        "<Text Name='Output' Size='400,150' Location='0,20' GetsInput='true' DropToParent='true' DragAccepts='ChatTab'/><TabbedPane Name='tabs' Size='400,20' DataSource='tabData' DragAccepts='Command'/>"
        "<DataSource Name='tabData'/></Page>"
        "<Page Name='persistent' Size='400,30' Location='0,170'>"
        "<Textbox Name='Input' Size='300,20'/><Button Name='buttonCollapse'/><Button Name='buttonExpand'/><Text Name='textChannel'/></Page>"
        "</Page></Page>"
        "<Page Name='MsgBox' Size='300,200' Location='300,200'><Page Name='InnerPage' Size='300,200'>"
        "<Composite Name='comp' Size='300,180'><Composite Name='cButtons' Size='300,30'><Button Name='b' Size='60,20'/></Composite>"
        "<Page Name='pText' Size='300,100'><Text Name='text' Size='280,100'/><Scrollbar Name='scroll' Size='16,100'/></Page></Composite>"
        "<Page Name='bg' Size='300,200'><Page Name='mmc' Size='300,20'><Button Name='close' Size='16,16'/></Page></Page>"
        "</Page></Page>"
        "</Page>";

    class TestHud : public SwgCuiHud
    {
    public:
        explicit TestHud(UIPage &page) : SwgCuiHud(page) {}
        using SwgCuiHud::pickObject;
    };

    class NullWindowManager : public SwgCuiHud::WindowManager
    {
    public:
        void update() override {}
    };

    UIPoint g_mouse(0, 0);

    UIMessage mouse(UIMessage::MessageType type, const UIPoint &p, bool leftHeld)
    {
        UIMessage m;
        m.Type = type;
        m.MouseCoords = p;
        m.Modifiers.LeftMouseDown = leftHeld;
        return m;
    }

    UIPoint centreOf(const UIWidget &w)
    {
        const UIPoint world = w.GetWorldLocation();
        return UIPoint(world.x + w.GetWidth() / 2, world.y + w.GetHeight() / 2);
    }

    // a left button drag through the manager: down, a move past the threshold, two moves over the target (the drop flag the DragOver sets is read by the next move), up
    void drag(const UIPoint &from, const UIPoint &to)
    {
        UIManager &m = UIManager::gUIManager();
        m.ProcessMessage(mouse(UIMessage::MouseMove, from, false));
        m.ProcessMessage(mouse(UIMessage::LeftMouseDown, from, true));
        m.ProcessMessage(mouse(UIMessage::MouseMove, UIPoint(from.x + 8, from.y + 8), true));
        m.ProcessMessage(mouse(UIMessage::MouseMove, to, true));
        m.ProcessMessage(mouse(UIMessage::MouseMove, UIPoint(to.x + 1, to.y), true));
        m.ProcessMessage(mouse(UIMessage::LeftMouseUp, UIPoint(to.x + 1, to.y), false));
    }

    // the popup the window pushed onto the context stack (UIMenuContext)
    UIPopupMenu *openPopup()
    {
        UIPage *const contextPage = UIMenuContext::GetContextPage();
        if (!contextPage)
            return nullptr;
        UIBaseObject::UIObjectList kids;
        contextPage->GetChildren(kids);
        for (UIBaseObject::UIObjectList::const_iterator it = kids.begin(); it != kids.end(); ++it)
            if (UIPopupMenu *const popup = dynamic_cast<UIPopupMenu *>(*it))
                return popup;
        return nullptr;
    }

    // the ContextRequest the UI sends for a right click on `context` (a tab button or the strip), then the press of the popup's item `item` (UIPopupMenu)
    bool popupSelect(SwgCuiChatWindowMediator &chat, UIWidget &context, const char *item, long *itemCount = nullptr)
    {
        UIMessage request;
        request.Type = UIMessage::ContextRequest;
        request.MouseCoords = UIPoint(3, 3);
        CHECK(!chat.OnMessage(&context, request));
        UIPopupMenu *const popup = openPopup();
        CHECK(popup != nullptr);
        if (!popup)
            return false;
        if (itemCount)
            *itemCount = popup->GetItemCount();
        UIButton *const button = dynamic_cast<UIButton *>(popup->GetChild(item));
        CHECK(button != nullptr);
        if (button)
            popup->OnButtonPressed(button);
        UIMenuContext::PopContextWidgets(nullptr);
        return button != nullptr;
    }

    std::vector<int> tabIds(SwgCuiChatWindow &core)
    {
        std::vector<int> ids;
        for (int i = 0; i < core.getTabCount(); ++i)
            ids.push_back(core.getTab(i)->getTabId());
        return ids;
    }

    ct::Tables tables()
    {
        ct::Tables t;
        t["ui"]["chat_tab_menu_tab_add"] = "Add tab";
        t["ui"]["chat_tab_menu_join_channel"] = "Join channel";
        t["ui"]["chat_tab_menu_font_size"] = "Font size";
        t["ui"]["chat_tab_menu_reset_defaults"] = "Reset defaults";
        t["ui"]["chat_tab_menu_tab_clone"] = "Clone tab";
        t["ui"]["chat_tab_menu_tab_delete"] = "Delete tab";
        t["ui"]["chat_tab_menu_tab_channels"] = "Channels";
        t["ui"]["chat_tab_confirm_reset_defaults"] = "Reset the chat tabs?";
        t["ui"]["chat_tab_default_recreated"] = "Recreated:";
        t["ui"]["yes"] = "Yes";
        t["ui"]["no"] = "No";
        return t;
    }

    struct Recorded
    {
        std::vector<int> editedTabIds;
        std::vector<std::string> actions;
    } g_recorded;
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink(&silentReport);
    FoundationDebug::setFatalHook(&fatalHook);
    PerThreadData::install();
    PerThreadData::threadInstall();
    ct::installLocalization(tables());
    DataTableManager::install(false);

    TestChatHost chatHost(CuiChatHost::get());
    CuiChatHost::set(&chatHost);
    SwgCuiCommandParserDefault::resetHost();
    SwgCuiChatWindowMediator::resetHooks();
    CuiMediatorHost::reset();
    SwgCuiHudServices::reset();
    SwgCuiHudServices::Services &hudServices = SwgCuiHudServices::services();
    hudServices.getMouseLocation = []() { return g_mouse; };
    hudServices.pickObject = [](const UIPoint &, const NetworkId &) { return NetworkId::cms_invalid; };
    WorldDropHost::install();                                                          // the production DragOver test of the world
    SwgCuiChatWindowBindings::install();                                               // the chat tab branch of the world drop, the drag info, the room ids, ...
    CHECK(static_cast<bool>(hudServices.readChatTabDrag) && static_cast<bool>(hudServices.dropChatTabIntoWorld));
    // the tab editor (a page this process does not load) and the action manager are recorded
    SwgCuiChatWindowMediator::hooks().openTabEditor = [](SwgCuiChatWindowMediator &, const Tab &tab) { g_recorded.editedTabIds.push_back(tab.getTabId()); };
    SwgCuiChatWindowMediator::hooks().performAction = [](const std::string &action, const Unicode::String &) { g_recorded.actions.push_back(action); };
    CuiMessageBox::install();

    UiLoader loader;
    UILoader::UIObjectList tops;
    CHECK(loader.LoadFromString(kDoc, tops) && !tops.empty());
    if (tops.empty())
        return 1;
    UIPage *const top = dynamic_cast<UIPage *>(tops.front());
    top->Attach(nullptr);
    top->Link();
    UIPage *const hudPage = dynamic_cast<UIPage *>(top->GetChild("hud"));
    UIPage *const chatPage = dynamic_cast<UIPage *>(hudPage->GetChild("chat"));
    // the popup style the ContextRequest looks for (UIWidget::FindPopupStyle: the page or a parent): one button style for the items
    {
        UIPopupMenuStyle *const popupStyle = new UIPopupMenuStyle;
        popupStyle->SetName("chatPopupStyle");
        UIButtonStyle *const buttonStyle = new UIButtonStyle;
        buttonStyle->SetName("chatPopupButtonStyle");
        popupStyle->SetButtonStyle(buttonStyle);
        top->AddChild(buttonStyle);
        top->AddChild(popupStyle);
        CHECK(chatPage->SetProperty(UIWidget::PropertyName::PopupStyle, W("chatPopupStyle")));
        CHECK(chatPage->GetPopupStyle() == popupStyle);
        // the tab strip's style (UITabbedPane::RecreateButtons builds no button without one): a middle button style whose text margins give the buttons a width
        // (no font is loaded in this process, so the text itself measures 0)
        UITabbedPaneStyle *const tabStyle = new UITabbedPaneStyle;
        tabStyle->SetName("chatTabStyle");
        UIButtonStyle *const tabButtonStyle = new UIButtonStyle;
        tabButtonStyle->SetName("chatTabButtonStyle");
        for (int state = 0; state < UIButtonStyle::S_Count; ++state)
            tabButtonStyle->GetTextMargin(state) = UIRect(20, 0, 20, 0);
        top->AddChild(tabButtonStyle);
        top->AddChild(tabStyle);
        tabStyle->SetButtonStyle(UITabbedPaneStyle::BST_middle, tabButtonStyle);
        UITabbedPane *const strip = dynamic_cast<UITabbedPane *>(chatPage->GetObjectFromPath("collapsing.tabs"));
        CHECK(strip != nullptr);
        if (strip)
            strip->SetStyle(tabStyle);
    }
    UIManager &ui = UIManager::gUIManager();
    ui.SetRootPage(top);
    ui.SetDrawCursor(true);

    TestHud *const hud = new TestHud(*hudPage);
    hud->fetch();
    hud->setWindowManager(new NullWindowManager);
    hud->activate();
    CuiWorkspace *const workspace = hud->getWorkspace();
    CHECK(workspace != nullptr);
    if (workspace)
        workspace->setEnabled(true);                                                   // the game workspace is enabled while the HUD runs

    SwgCuiChatWindowMediator *const chat = new SwgCuiChatWindowMediator(*chatPage, 0, true);
    chat->fetch();
    workspace->addMediator(*chat);
    chat->activate();
    chat->setEnabled(true);                                                            // the workspace enables windows while the game pointer is active (not in this process)
    SwgCuiChatWindow &core = chat->getCore();
    CHECK_EQ(core.getTabCount(), 4);
    UITabbedPane *const tabs = chat->getTabs();
    CHECK(tabs && tabs->GetTabCount() == 4);
    for (int i = 0; i < 4 && tabs; ++i)
    {
        UIButton *const button = tabs->GetTabButton(i);
        CHECK(button && button->IsDragable() && button->GetWidth() > 0);
        if (button)
        {
            // the drag data: "/ui action chatTab <id>" and the id as the command value
            UIString cmd;
            CHECK(button->GetProperty(UILowerString("CmdStr"), cmd));
            char expected[64];
            std::snprintf(expected, sizeof(expected), "/ui action chatTab %d", core.getTab(i)->getTabId());
            CHECK_STR(N(cmd).c_str(), expected);
        }
    }

    // ---- 1. a tab dragged into the world opens a second window holding it ------------------------------------------------------------------------------------------
    SwgCuiChatWindowMediator *torn = nullptr;
    {
        const int combatId = core.getTab(1)->getTabId();
        UIButton *const combatButton = tabs->GetTabButton(1);
        const unsigned int reportsBefore = SwgCuiHudServices::unimplementedCount();
        CHECK(combatButton != nullptr);
        const UIPoint grab = combatButton ? centreOf(*combatButton) : UIPoint(0, 0);
        g_mouse = UIPoint(700, 100);
        hud->pickObject(NetworkId::cms_invalid);                                       // the pick point the drop is offset from (+0x19c / +0x1a0)
        drag(grab, UIPoint(700, 100));
        CHECK(!ui.GetDragObject());
        CHECK_EQ(SwgCuiHudServices::unimplementedCount(), reportsBefore);              // the chat tab branch took the drop (WorldDropHost's report is not reached)
        std::vector<SwgCuiChatWindowMediator *> windows;
        SwgCuiChatWindowMediator::getWindows(0, windows);
        CHECK_EQ(static_cast<int>(windows.size()), 2);
        CHECK_EQ(core.getTabCount(), 3);
        CHECK_EQ(core.findChatTabByTabId(combatId), -1);
        if (windows.size() == 2)
        {
            torn = windows[1];
            CHECK(!torn->isRootWindow());
            CHECK_EQ(torn->getWindowId(), 1);                                          // the first free id of the ground scene
            CHECK_EQ(torn->getCore().getTabCount(), 1);
            CHECK_EQ(torn->getCore().findChatTabByTabId(combatId), 0);
            CHECK_EQ(static_cast<int>(torn->getCore().getTab(0)->getDefaultChannel().type), static_cast<int>(SwgCuiChatWindow::CT_combat));
            CHECK(torn->isActive());
            CHECK(workspace->hasMediator(*torn));
            CHECK(&torn->getPage() != chatPage && torn->getPage().GetParent() == hudPage);
            CHECK(torn->getInput() && !torn->getInput()->IsEnabled());                // a torn-off window has no command line
            // the root window saved the torn-off window
            CHECK_EQ(chatHost.integers["SwgCuiChatWindow/numWindowsTurnOff"], 1);
            CHECK_EQ(chatHost.integers["SwgCuiChatWindow/tornOffPrefix__0_tornOffIndex"], 1);
            CHECK_EQ(chatHost.integers["SwgCuiChatWindow/tornOffIndex"], 3);          // the tab count, under the same key literal as in the 2005 binary
        }
    }

    // ---- 2. the torn-off window's tab dragged onto the root window's output: it moves back, the empty torn-off window closes ----------------------------------------
    if (torn)
    {
        torn->setEnabled(true);
        const int combatId = torn->getCore().getTab(0)->getTabId();
        UIButton *const button = torn->getTabs()->GetTabButton(0);
        CHECK(button != nullptr);
        if (button)
        {
            // over its own window the drop is refused (the window holds the tab), over the root window's output it is accepted
            drag(centreOf(*button), centreOf(*chat->getOutput()));
            CHECK_EQ(core.getTabCount(), 4);
            CHECK_EQ(core.findChatTabByTabId(combatId), 3);
            CHECK_EQ(torn->getCore().getTabCount(), 0);
            CHECK(!torn->isActive());                                                  // a torn-off window without tabs deactivates
        }
        workspace->removeMediator(*torn);                                              // the workspace held the only reference (fetched it): it goes
        torn = nullptr;
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        CHECK_EQ(static_cast<int>(SwgCuiChatWindow::getWindows(0).size()), 1);
    }

    // ---- 3. the popup menu --------------------------------------------------------------------------------------------------------------------------------------
    {
        long items = 0;
        // over the strip: add, join, font, reset defaults; "tab_add" appends a tab that shows no channel and holds the text "New Tab"
        CHECK(popupSelect(*chat, *tabs, "tab_add", &items));
        CHECK_EQ(items, 4L);
        CHECK_EQ(core.getTabCount(), 5);
        CHECK_EQ(static_cast<int>(core.getTab(4)->getDefaultChannel().type), static_cast<int>(SwgCuiChatWindow::CT_none));
        CHECK_STR(N(core.getTab(4)->getText()).c_str(), "New Tab");
        // over a tab: the four plus clone, delete, channels; "tab_clone" copies the tab (same id) into the window
        const int firstId = core.getTab(0)->getTabId();
        CHECK(popupSelect(*chat, *tabs->GetTabButton(0), "tab_clone", &items));
        CHECK_EQ(items, 7L);
        CHECK_EQ(core.getTabCount(), 6);
        CHECK_EQ(core.getTab(5)->getTabId(), firstId);
        CHECK(core.getTab(5)->getDefaultChannel() == core.getTab(0)->getDefaultChannel());
        // "tab_delete" removes the tab under the menu
        CHECK(popupSelect(*chat, *tabs->GetTabButton(5), "tab_delete"));
        CHECK_EQ(core.getTabCount(), 5);
        CHECK_EQ(tabs->GetTabCount(), 5L);
        // "tab_channels" and a double click on the strip open the tab editor on the tab
        g_recorded.editedTabIds.clear();
        CHECK(popupSelect(*chat, *tabs->GetTabButton(2), "tab_channels"));
        UIMessage dbl;
        dbl.Type = UIMessage::LeftMouseDoubleClick;
        UIButton *const third = tabs->GetTabButton(1);
        dbl.MouseCoords = UIPoint(third->GetLocation().x + 2, 2);
        CHECK(!chat->OnMessage(tabs, dbl));
        CHECK_EQ(static_cast<int>(g_recorded.editedTabIds.size()), 2);
        if (g_recorded.editedTabIds.size() == 2)
        {
            CHECK_EQ(g_recorded.editedTabIds[0], core.getTab(2)->getTabId());
            CHECK_EQ(g_recorded.editedTabIds[1], core.getTab(1)->getTabId());
        }
        // "tab_channel_join" performs the chat room browser action
        CHECK(popupSelect(*chat, *tabs, "tab_channel_join"));
        CHECK(g_recorded.actions.size() == 1 && g_recorded.actions[0] == "chatRoomBrowser");
        CHECK_EQ(chat->getPopupTabIndex(), -1);

        // "tab_reset_defaults": the yes / no box; No keeps the tabs, Yes recreates the four default tabs with the localized note
        for (int pass = 0; pass < 2; ++pass)
        {
            CHECK(popupSelect(*chat, *tabs, "tab_reset_defaults"));
            CuiMessageBox *const box = chat->getResetDefaultsBox();
            CHECK(box != nullptr);
            if (!box)
                break;
            CHECK(N(box->getUIText()->GetLocalText()).find("Reset the chat tabs?") != std::string::npos);
            // the box's button of the wanted type (reads the button type property)
            UIButton *wanted = nullptr;
            UIBaseObject::UIObjectList kids;
            box->getInnerPage()->GetObjectFromPath("comp.cButtons")->GetChildren(kids);
            for (UIBaseObject::UIObjectList::const_iterator it = kids.begin(); it != kids.end(); ++it)
            {
                UIButton *const b = dynamic_cast<UIButton *>(*it);
                long type = 0;
                if (b && b->GetPropertyLong(UILowerString("BUTTON_TYPE"), type) && type == (pass == 0 ? CuiMessageBox::GBT_No : CuiMessageBox::GBT_Yes))
                    wanted = b;
            }
            CHECK(wanted != nullptr);
            if (wanted)
                box->OnButtonPressed(wanted);
            CHECK(chat->getResetDefaultsBox() == nullptr);
            if (pass == 0)
                CHECK_EQ(core.getTabCount(), 5);
            else
            {
                CHECK_EQ(core.getTabCount(), 4);
                const int types[4] = { SwgCuiChatWindow::CT_spatial, SwgCuiChatWindow::CT_combat, SwgCuiChatWindow::CT_planet, SwgCuiChatWindow::CT_quest };
                for (int i = 0; i < core.getTabCount() && i < 4; ++i)
                {
                    CHECK_EQ(static_cast<int>(core.getTab(i)->getDefaultChannel().type), types[i]);
                    CHECK(N(core.getTab(i)->getText()).compare(0, 11, "Recreated: ") == 0);
                }
            }
            CuiMessageBox::update();
        }
    }

    // ---- 4. the chat actions: chatTab <id> selects the tab of that id, next / previous wrap ----------------------------------------------------------------------
    {
        char id[16];
        std::snprintf(id, sizeof(id), "%d", core.getTab(2)->getTabId());
        CHECK(chat->performChatAction("chatTab", W(id)));
        CHECK_EQ(tabs->GetActiveTab(), 2L);
        CHECK(SwgCuiChatWindowMediator::selectTabByTabId(core.getTab(3)->getTabId()));
        CHECK_EQ(tabs->GetActiveTab(), 3L);
        CHECK(!SwgCuiChatWindowMediator::selectTabByTabId(99999));
        CHECK(chat->performChatAction("chatTabNext", Unicode::String()));
        CHECK_EQ(tabs->GetActiveTab(), 0L);
        CHECK(chat->performChatAction("chatTabPrev", Unicode::String()));
        CHECK_EQ(tabs->GetActiveTab(), 3L);
        // text for a tab that is not shown: its button turns to the unseen colour (both white in this build) and the output keeps the active tab's text
        core.onSpatialChatReceived(W("unseen line"));
        CHECK(core.getTab(0)->isModified(ChannelId(SwgCuiChatWindow::CT_spatial)));
        CHECK(N(chat->getOutput()->GetLocalText()).find("unseen line") == std::string::npos);
        tabs->SetActiveTab(0);
        chat->OnTabbedPaneChanged(tabs);
        CHECK(N(chat->getOutput()->GetLocalText()).find("unseen line") != std::string::npos);
    }

    // ---- 5. the settings: a new root window takes the saved tabs and recreates the torn-off windows ------------------------------------------------------------
    {
        core.getTab(1)->setUserAssignedName(W("Fights"));
        tabs->SetActiveTab(1);
        chat->saveSettings();
        const std::vector<int> savedIds = tabIds(core);
        const int savedCount = core.getTabCount();

        workspace->removeMediator(*chat);
        chat->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        CHECK(SwgCuiChatWindow::getWindows(0).empty());
        // as if one window had been torn off (its id 4); set after the window went (CuiMediator::deactivate saves the settings once more, vtable +0x14)
        chatHost.integers["SwgCuiChatWindow/numWindowsTurnOff"] = 1;
        chatHost.integers["SwgCuiChatWindow/tornOffPrefix__0_tornOffIndex"] = 4;

        UILoader::UIObjectList tops2;
        UiLoader loader2;
        CHECK(loader2.LoadFromString(kDoc, tops2) && !tops2.empty());
        if (!tops2.empty())
        {
            UIPage *const top2 = dynamic_cast<UIPage *>(tops2.front());
            top2->Attach(nullptr);
            top2->Link();
            UIPage *const page2 = dynamic_cast<UIPage *>(top2->GetObjectFromPath("hud.chat"));
            SwgCuiChatWindowMediator *const fresh = new SwgCuiChatWindowMediator(*page2, 0, true);
            fresh->fetch();
            fresh->loadSettings();
            SwgCuiChatWindow &freshCore = fresh->getCore();
            CHECK_EQ(freshCore.getTabCount(), savedCount);
            for (int i = 0; i < freshCore.getTabCount() && i < savedCount; ++i)
                CHECK_EQ(freshCore.getTab(i)->getTabId(), savedIds[static_cast<size_t>(i)]);
            CHECK(freshCore.getTabCount() > 1 && N(freshCore.getTab(1)->getUserAssignedName()) == "Fights");
            CHECK_EQ(fresh->getTabs()->GetActiveTab(), 1L);
            std::vector<SwgCuiChatWindowMediator *> windows;
            SwgCuiChatWindowMediator::getWindows(0, windows);
            CHECK_EQ(static_cast<int>(windows.size()), 2);                             // the saved torn-off window comes back (with its id, opened next frame)
            if (windows.size() == 2)
                CHECK_EQ(windows[1]->getWindowId(), 4);
            // the recreated window is nobody's reference yet (without a workspace): the forced collection below deletes it with the root window
            fresh->release();
            CuiMediator::updateAll(0.0f);
            CuiMediator::garbageCollect(true);
            top2->Detach(nullptr);
        }
    }

    ui.SetRootPage(nullptr);
    hud->deactivate();
    hud->release();
    CuiMediator::garbageCollect(true);
    SwgCuiChatWindowBindings::remove();
    WorldDropHost::remove();
    CuiMessageBox::remove();
    CuiChatHost::set(nullptr);
    top->Detach(nullptr);

    std::printf("w18_01_chat_window_ui_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
