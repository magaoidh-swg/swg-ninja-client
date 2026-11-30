// w16_01_consumer_test -- the game consumers of the drag and drop reached through the real message flow of the UI library (UIManager::ProcessMessage /
// Update), with expectations derived by hand:
//   SwgCuiToolbar::OnMessage            a command dragged from outside the toolbar onto a slot: DragOver sets the slot's DropFlagOk (no object: ok), DragEnd with a drag
//                                       counter that moved since the toolbar's last DragStart fills the slot from the dragged widget (CuiDragInfo); a slot dragged
//                                       onto another slot (DragStart recorded the pane / slot and the UIManager +0xd4 counter) moves the entry and empties the source slot
//   SwgCuiHud::OnMessage                DragOver turns the HUD page's DropFlagOk off, then the world drop test decides (bound by WorldDropHost); DragEnd calls
//                                       the world drop with the pick point (+0x19c / +0x1a0) plus the drag echo offset of the UIManager
//   WorldDropHost                       a chat tab drag ("/ui action chatTab " command string with a command value) may be dropped anywhere; a game object needs a hovered
//                                       object; without a window manager the chat tab drop does nothing
#include "CuiCoreTestSupport.h"

#include "Object.h"

#include "CuiDragInfo.h"
#include "CuiMediatorHost.h"
#include "Fatal.h"
#include "PerThreadData.h"
#include "SwgCuiHud.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiToolbar.h"
#include "SwgCuiToolbarHost.h"
#include "UIDataSource.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UITabbedPane.h"
#include "UIText.h"
#include "UIVolumePage.h"
#include "WorldDropHost.h"

#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0;
#define CHECK(c) do { if (!(c)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

    UIString W(const char *s) { return UIUnicode::narrowToWide(s); }

    class Loader : public UILoader
    {
    public:
        Loader()
        {
            AddToken("Data", &m_data);
            AddToken("Button", &m_button);
            AddToken("Image", &m_image);
            AddToken("VolumePage", &m_volume);
            AddToken("TabbedPane", &m_tabs);
            AddToken("Text", &m_text);
        }
    private:
        UIStandardLoader<CuiTest::TestData> m_data;
        UIStandardLoader<CuiTest::TestButton> m_button;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<UIVolumePage> m_volume;
        UIStandardLoader<UITabbedPane> m_tabs;
        UIStandardLoader<UIText> m_text;
    };

    UIPage *load(const std::string &doc, UIPage *&top)
    {
        Loader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        top = dynamic_cast<UIPage *>(tops.front());
        return top;
    }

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

    // a left button drag from `from` to `to` through the manager (down, a move past the threshold, the move onto the target, the release)
    void drag(const UIPoint &from, const UIPoint &to)
    {
        UIManager &m = UIManager::gUIManager();
        m.ProcessMessage(mouse(UIMessage::MouseMove, from, false));
        m.ProcessMessage(mouse(UIMessage::LeftMouseDown, from, true));
        m.ProcessMessage(mouse(UIMessage::MouseMove, UIPoint(from.x + 8, from.y + 8), true));
        m.ProcessMessage(mouse(UIMessage::MouseMove, to, true));
        m.ProcessMessage(mouse(UIMessage::LeftMouseUp, to, false));
    }

    std::map<std::string, int> g_intSettings;
    std::map<std::string, std::string> g_dataSettings;

    std::string slotPages()
    {
        std::string out;
        for (int i = 0; i < 24; ++i)
            out += "<Page Name='" + std::to_string(i) + "' Size='24,24'/>";
        return out;
    }

    void testToolbar()
    {
        std::printf("-- SwgCuiToolbar through UIManager::ProcessMessage\n");
        CuiMediatorHost::reset();
        SwgCuiToolbarHost::reset();
        SwgCuiToolbarHost::Services &s = SwgCuiToolbarHost::services();
        s.settingsSaveInteger = [](const std::string &o, const std::string &n, int v) { g_intSettings[o + "/" + n] = v; };
        s.settingsSaveData = [](const std::string &o, const std::string &n, const std::string &v) { g_dataSettings[o + "/" + n] = v; };
        s.settingsLoadInteger = [](const std::string &, const std::string &, int &) { return false; };
        s.settingsLoadData = [](const std::string &, const std::string &, std::string &) { return false; };

        const std::string doc =
            "<Page Name='top' Size='800,600'><Page Name='tb' Size='400,120'>"
            "<Data Name='CodeData'/>"
            "<VolumePage Name='volumePage' Size='300,60' CellSize='24,24' CellPadding='2,2'>" + slotPages() + "</VolumePage>"
            "<TabbedPane Name='tabs' Location='0,70' Size='300,20'/>"
            "<Page Name='sampleItemPage' Size='24,24'/><Button Name='sampleItemButton' Size='24,24'/><Image Name='sampleSeparatorWidget' Size='4,24'/>"
            "<VolumePage Name='volumeKeyBindings' Location='0,95' Size='300,20'><Text Name='k0'/><Text Name='k1'/></VolumePage>"
            "<Text Name='textPane' Location='310,0' Size='80,20'/>"
            "</Page>"
            "<Page Name='commandIcon' Location='600,400' Size='32,32' Dragable='true' DragType='Command' CmdStr='/dance'/>"
            "</Page>";
        UIPage *top = nullptr;
        if (!load(doc, top))
        {
            CHECK(false);
            return;
        }
        top->Attach(nullptr);
        UIPage *const page = dynamic_cast<UIPage *>(top->GetChild("tb"));
        UITabbedPane *const tabs = dynamic_cast<UITabbedPane *>(page->GetChild("tabs"));
        UIDataSource *const ds = new UIDataSource;
        ds->SetName("tabData");
        tabs->AddChild(ds);
        tabs->SetDataSource(ds);
        SwgCuiToolbar *const tb = new SwgCuiToolbar(*page, false);
        tb->fetch();
        tb->activate();
        tb->setupDefaults();
        tb->setupTabData();
        tb->switchToPane(0);
        UIManager &m = UIManager::gUIManager();
        m.SetRootPage(top);
        m.SetDrawCursor(true);

        // the defaults leave slots 5 and 6 of pane 0 empty
        UIWidget *const slot3 = tb->getToolbarItemWidget(5);
        UIWidget *const slot8 = tb->getToolbarItemWidget(6);
        CHECK(slot3 != nullptr && slot8 != nullptr);
        CHECK(tb->getToolbarItem(5)->type == CuiDragInfoTypes::CDIT_none && tb->getToolbarItem(6)->type == CuiDragInfoTypes::CDIT_none);
        if (slot3 && slot8)
        {
            // from outside: the command icon onto slot 5
            const int counter = m.GetDragCounter();
            UIWidget *const icon = dynamic_cast<UIWidget *>(top->GetChild("commandIcon"));
            drag(centreOf(*icon), centreOf(*slot3));
            CHECK(m.GetDragCounter() == counter + 1);
            CHECK(tb->getToolbarItem(5)->type == CuiDragInfoTypes::CDIT_command);
            CHECK(tb->getToolbarItem(5)->str == "/dance");
            CHECK(!m.GetDragObject());

            // inside the toolbar: slot 5 onto slot 6 moves the entry (the slot widgets were rebuilt by populateSlot: look them up again)
            UIWidget *const from = tb->getToolbarItemWidget(5);
            UIWidget *const to = tb->getToolbarItemWidget(6);
            CHECK(from && from->IsDragable() && from->AcceptsDragType(W("Command")));
            if (from && to)
            {
                drag(centreOf(*from), centreOf(*to));
                CHECK(tb->getToolbarItem(6)->type == CuiDragInfoTypes::CDIT_command && tb->getToolbarItem(6)->str == "/dance");
                CHECK(tb->getToolbarItem(5)->type == CuiDragInfoTypes::CDIT_none);
            }
            // a drop beside the toolbar: DragCancel, nothing changes
            UIWidget *const again = tb->getToolbarItemWidget(6);
            if (again)
            {
                drag(centreOf(*again), UIPoint(700, 100));
                CHECK(tb->getToolbarItem(6)->str == "/dance");
            }
        }
        CHECK(!g_intSettings.empty() || !g_dataSettings.empty());               // saveSettings ran after the drops

        m.SetRootPage(nullptr);
        tb->deactivate();
        tb->release();
        CuiMediator::garbageCollect(true);
        top->Detach(nullptr);
    }

    // the HUD with the pick (protected) reachable
    class TestHud : public SwgCuiHud
    {
    public:
        explicit TestHud(UIPage &page) : SwgCuiHud(page) {}
        using SwgCuiHud::pickObject;
    };

    struct WorldCalls
    {
        int tests = 0;
        int drops = 0;
        bool answer = false;
        std::string lastType;
        UIPoint lastPoint;
        bool lastHaveWindowManager = true;
    } g_world;

    void testHud()
    {
        std::printf("-- SwgCuiHud (DragOver / DragEnd onto the world)\n");
        CuiMediatorHost::reset();
        SwgCuiHudServices::reset();
        SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        s.isWorldDropOk = [](const UIWidget &object, const NetworkId &) {
            ++g_world.tests;
            UIString type;
            object.GetProperty(UIWidget::PropertyName::DragType, type);
            g_world.lastType = UIUnicode::wideToNarrow(type);
            return g_world.answer;
        };
        s.dropOnWorld = [](const UIWidget &, const NetworkId &, const UIPoint &point, bool haveWindowManager) {
            ++g_world.drops;
            g_world.lastPoint = point;
            g_world.lastHaveWindowManager = haveWindowManager;
        };
        s.getMouseLocation = []() { return UIPoint(321, 123); };
        s.pickObject = [](const UIPoint &, const NetworkId &) { return NetworkId::cms_invalid; };

        const std::string doc =
            "<Page Name='top' Size='1000,600'><Page Name='hud' Size='800,600' DragAccepts='Command'>"
            "<Data Name='CodeData' reticleImage='reticle' selectionBoxPage='box'/>"
            "<Image Name='reticle' Size='32,32' GetsInput='false'/><Page Name='box' Size='40,40' GetsInput='false'/>"
            "</Page>"
            "<Page Name='commandIcon' Location='900,400' Size='32,32' Dragable='true' DragType='Command' CmdStr='/ui action chatTab 2' DragCommandValue='2'/>"
            "</Page>";
        UIPage *top = nullptr;
        if (!load(doc, top))
        {
            CHECK(false);
            return;
        }
        top->Attach(nullptr);
        UIPage *const page = dynamic_cast<UIPage *>(top->GetChild("hud"));
        TestHud *const hud = new TestHud(*page);
        hud->fetch();
        hud->activate();
        hud->pickObject(NetworkId::cms_invalid);                                  // the pick point (+0x19c / +0x1a0) := the mouse
        UIManager &m = UIManager::gUIManager();
        m.SetRootPage(top);
        m.SetDrawCursor(true);
        UIWidget *const icon = dynamic_cast<UIWidget *>(top->GetChild("commandIcon"));

        // refused: DragOver asked, the page's flag stays off, the release cancels (no drop call)
        g_world = WorldCalls();
        g_world.answer = false;
        m.ProcessMessage(mouse(UIMessage::MouseMove, centreOf(*icon), false));
        m.ProcessMessage(mouse(UIMessage::LeftMouseDown, centreOf(*icon), true));
        m.ProcessMessage(mouse(UIMessage::MouseMove, UIPoint(910, 410), true));
        m.ProcessMessage(mouse(UIMessage::MouseMove, UIPoint(200, 200), true));
        CHECK(g_world.tests == 1 && g_world.lastType == "Command");
        CHECK(!page->IsDropOk(*icon, W("Command"), UIPoint(0, 0)));
        // drag good is worked out (GetDragTarget with the page's IsDropOk) BEFORE the DragOver the flag answers: the next move sees the refusal
        m.ProcessMessage(mouse(UIMessage::MouseMove, UIPoint(201, 200), true));
        CHECK(g_world.tests == 2);
        CHECK(!m.IsDragGood());
        m.ProcessMessage(mouse(UIMessage::LeftMouseUp, UIPoint(200, 200), false));
        CHECK(g_world.drops == 0);

        // accepted: the flag goes on, the drop reaches with the pick point plus the echo offset (the icon drags itself: offset = -(point in the icon))
        g_world = WorldCalls();
        g_world.answer = true;
        const UIPoint grab = centreOf(*icon);
        m.ProcessMessage(mouse(UIMessage::MouseMove, grab, false));
        m.ProcessMessage(mouse(UIMessage::LeftMouseDown, grab, true));
        m.ProcessMessage(mouse(UIMessage::MouseMove, UIPoint(grab.x + 8, grab.y + 8), true));
        const UIPoint echo = m.getDragEchoOffset();
        CHECK(echo.x == -24 && echo.y == -24);                                    // the move started the drag at (16 + 8, 16 + 8) inside the icon
        m.ProcessMessage(mouse(UIMessage::MouseMove, UIPoint(200, 200), true));
        CHECK(g_world.tests == 1);
        CHECK(page->IsDropOk(*icon, W("Command"), UIPoint(0, 0)));
        m.ProcessMessage(mouse(UIMessage::MouseMove, UIPoint(201, 200), true));
        CHECK(m.IsDragGood());
        m.ProcessMessage(mouse(UIMessage::LeftMouseUp, UIPoint(200, 200), false));
        CHECK(g_world.drops == 1);
        CHECK(g_world.lastPoint.x == 321 - 24 && g_world.lastPoint.y == 123 - 24);
        CHECK(!g_world.lastHaveWindowManager);
        CHECK(!m.GetDragObject());

        // the production binding (WorldDropHost): the chat tab drag may be dropped on the world; without a window manager nothing happens
        WorldDropHost::install();
        CHECK(WorldDropHost::isInstalled());
        CHECK(WorldDropHost::isWorldDropOk(*icon, NetworkId::cms_invalid));
        const unsigned int reportsBefore = SwgCuiHudServices::unimplementedCount();
        WorldDropHost::dropOnWorld(*icon, NetworkId::cms_invalid, UIPoint(1, 2), false);
        CHECK(SwgCuiHudServices::unimplementedCount() == reportsBefore);
        WorldDropHost::dropOnWorld(*icon, NetworkId::cms_invalid, UIPoint(1, 2), true);   // the chat window move has no implementation: reported
        CHECK(SwgCuiHudServices::unimplementedCount() == reportsBefore + 1);
        m.ProcessMessage(mouse(UIMessage::MouseMove, grab, false));
        m.ProcessMessage(mouse(UIMessage::LeftMouseDown, grab, true));
        m.ProcessMessage(mouse(UIMessage::MouseMove, UIPoint(grab.x + 8, grab.y + 8), true));
        m.ProcessMessage(mouse(UIMessage::MouseMove, UIPoint(250, 250), true));
        m.ProcessMessage(mouse(UIMessage::MouseMove, UIPoint(251, 250), true));
        CHECK(m.IsDragGood());
        m.ProcessMessage(mouse(UIMessage::LeftMouseUp, UIPoint(250, 250), false));
        WorldDropHost::remove();

        m.SetRootPage(nullptr);
        hud->deactivate();
        hud->release();
        CuiMediator::garbageCollect(true);
        top->Detach(nullptr);
    }

    void testVolumePageDragSelect()
    {
        std::printf("-- UIVolumePage::ProcessMessage (the click selection, the drag selection +0x170 that a DragStart ends)\n");
        UIPage *top = nullptr;
        if (!load("<Page Name='top' Size='300,300'><VolumePage Name='vp' Size='100,100' CellSize='20,20' CellPadding='2,2'/></Page>", top))
        {
            CHECK(false);
            return;
        }
        top->Attach(nullptr);
        UIVolumePage *const vp = dynamic_cast<UIVolumePage *>(top->GetChild("vp"));
        std::vector<UIPage *> cells;
        for (int i = 0; i < 8; ++i)
        {
            UIPage *const p = new UIPage;
            p->SetName("c" + std::to_string(i));
            p->SetSize(UISize(20, 20));
            vp->AddChild(p);
            cells.push_back(p);
        }
        vp->Pack();
        const long columns = vp->GetCellCount().x;
        CHECK(columns >= 2 && columns < 8);
        const auto centre = [](const UIWidget &w) { return UIPoint(w.GetLocation().x + 10, w.GetLocation().y + 10); };

        UIMessage downMsg = mouse(UIMessage::LeftMouseDown, centre(*cells[0]), true);
        CHECK(vp->ProcessMessage(downMsg));                                        // a cell was selected; the drag selection starts
        CHECK(vp->GetLastSelectedChild() == cells[0] && cells[0]->IsActivated());
        CHECK(vp->ProcessMessage(mouse(UIMessage::MouseMove, centre(*cells[1]), true)));
        CHECK(vp->GetLastSelectedChild() == cells[1] && cells[1]->IsActivated() && !cells[0]->IsActivated());
        // beyond the right edge in the last column of the first row: the point is clamped into that cell (with the clamp flag)
        CHECK(vp->ProcessMessage(mouse(UIMessage::MouseMove, UIPoint(cells[static_cast<size_t>(columns - 1)]->GetLocation().x + 35, 5), true)));
        CHECK(vp->GetLastSelectedChild() == cells[static_cast<size_t>(columns - 1)]);
        // a drag of a cell took over: DragStart ends the drag selection
        UIMessage start;
        start.Type = UIMessage::DragStart;
        start.DragSource = cells[2];
        start.DragObject = cells[2];
        CHECK(!vp->ProcessMessage(start));
        CHECK(!vp->ProcessMessage(mouse(UIMessage::MouseMove, centre(*cells[0]), true)));
        CHECK(vp->GetLastSelectedChild() == cells[static_cast<size_t>(columns - 1)]);
        // the button release ends it as well
        CHECK(vp->ProcessMessage(downMsg));
        CHECK(vp->GetLastSelectedChild() == cells[0]);
        CHECK(!vp->ProcessMessage(mouse(UIMessage::LeftMouseUp, centre(*cells[0]), false)));
        CHECK(!vp->ProcessMessage(mouse(UIMessage::MouseMove, centre(*cells[1]), true)));
        CHECK(vp->GetLastSelectedChild() == cells[0]);
        // review shift adds cells (multi selection page); control toggles one off and the last selection moves to the LAST activated child in list order
        // (walks the children backwards through the node's prev link), not the first
        const auto click = [&](size_t index, bool shift, bool control)
        {
            UIMessage m = mouse(UIMessage::LeftMouseDown, centre(*cells[index]), true);
            m.Modifiers.LeftShift = shift;
            m.Modifiers.LeftControl = control;
            const bool taken = vp->ProcessMessage(m);
            vp->ProcessMessage(mouse(UIMessage::LeftMouseUp, centre(*cells[index]), false));
            return taken;
        };
        CHECK(click(1, false, false));
        CHECK(click(4, true, false));
        CHECK(click(6, true, false));
        CHECK(cells[1]->IsActivated() && cells[4]->IsActivated() && cells[6]->IsActivated() && vp->GetLastSelectedChild() == cells[6]);
        CHECK(!vp->GetDoMultiSelection());                                         // +0x15d only stands while the callback runs
        CHECK(click(6, false, true));                                              // toggled off: cells 1 and 4 stay, the last activated one (4) is the last selection
        CHECK(!cells[6]->IsActivated() && cells[4]->IsActivated() && cells[1]->IsActivated());
        CHECK(vp->GetLastSelectedChild() == cells[4]);
        CHECK(click(4, false, true));
        CHECK(vp->GetLastSelectedChild() == cells[1]);
        CHECK(click(1, false, true));                                              // nothing activated any more: no last selection
        CHECK(vp->GetLastSelectedChild() == nullptr);
        CHECK(click(3, false, true));                                              // control on an inactive cell turns it on and makes it the last selection
        CHECK(cells[3]->IsActivated() && vp->GetLastSelectedChild() == cells[3]);
        CHECK(click(0, false, false));
        CHECK(vp->GetLastSelectedChild() == cells[0] && !cells[3]->IsActivated());
        // not selectable: the press is not taken
        vp->SetProperty(UIVolumePage::PropertyName::CellSelectable, W("false"));
        CHECK(!vp->ProcessMessage(mouse(UIMessage::LeftMouseDown, centre(*cells[1]), true)));
        CHECK(vp->GetLastSelectedChild() == cells[0]);
        top->Detach(nullptr);
    }

    void testChatTabDrag()
    {
        std::printf("-- WorldDropHost::isChatTabDrag\n");
        CHECK(WorldDropHost::getChatTabPrefix() == "/ui action chatTab ");
        CuiDragInfo info;
        info.type = CuiDragInfoTypes::CDIT_command;
        info.str = "/ui action chatTab 4";
        info.commandValueValid = true;
        CHECK(WorldDropHost::isChatTabDrag(info));
        info.commandValueValid = false;                                           // +0x40 must be set
        CHECK(!WorldDropHost::isChatTabDrag(info));
        info.commandValueValid = true;
        info.str = "/ui action chatTab ";                                         // the prefix alone is enough
        CHECK(WorldDropHost::isChatTabDrag(info));
        info.str = "/ui action chatTab";                                          // shorter: no
        CHECK(!WorldDropHost::isChatTabDrag(info));
        info.str = "/UI action chatTab 4";                                        // compared bytewise
        CHECK(!WorldDropHost::isChatTabDrag(info));
        info.str = "/ui action chatTab 4";
        info.type = CuiDragInfoTypes::CDIT_macro;
        CHECK(WorldDropHost::isChatTabDrag(info));
        info.type = CuiDragInfoTypes::CDIT_object;
        CHECK(!WorldDropHost::isChatTabDrag(info));
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    UIVolumePage::registerLoader();
    UIManager::SetTimeSource([]() { return 1000ul; });
    testChatTabDrag();
    testVolumePageDragSelect();
    testToolbar();
    testHud();
    if (g_failures)
    {
        std::printf("%d FAILURES\n", g_failures);
        return 1;
    }
    std::printf("w16_01_consumer_test: all checks passed\n");
    return 0;
}
