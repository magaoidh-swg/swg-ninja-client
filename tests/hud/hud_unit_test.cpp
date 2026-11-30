// hud_unit_test -- behaviour of CuiWorkspace (+ glass pane, icon), CuiMenuInfoHelper and CuiRadialMenuManager.  Every expected value is derived by hand from the
// behaviour of the original client.
#include "TestHarness.h"
#include "CuiCoreTestSupport.h"
#include "RecordingCanvas.h"

#include "CuiIoWin.h"
#include "CuiMediator.h"
#include "CuiMediatorHost.h"
#include "CuiMenuInfoHelper.h"
#include "CuiRadialMenuManager.h"
#include "CuiWorkspace.h"
#include "CuiWorkspaceGlassPane.h"
#include "CuiWorkspaceIcon.h"
#include "Emitter.h"
#include "Fatal.h"
#include "Message.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjControllerMessages.h"
#include "PerThreadData.h"
#include "Receiver.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIPopupMenu.h"
#include "UIRadialMenu.h"
#include "UIWidget.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace CuiTest;

namespace
{
    void resetWorld()
    {
        CuiMediatorHost::reset();
        CuiWorkspace::installHostBridge();
    }

    const char *const kDoc =
        "<Page Name='top' Size='800,600'>"
        "<Page Name='glowFocused' Size='10,10' Visible='true'/>"
        "<Page Name='a' Location='100,100' Size='200,100' Visible='true' GetsInput='true'/>"
        "<Page Name='b' Location='400,100' Size='200,100' Visible='true' GetsInput='true'/>"
        "</Page>";

    UIRect rectOf(const UIWidget *w) { return w->GetRect(); }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testWorkspaceBasics()
    {
        std::printf("-- CuiWorkspace: construction, mediators, focus\n");
        resetWorld();
        UIPage *top = loadPage(kDoc, nullptr);
        UIPage *pageA = dynamic_cast<UIPage *>(top->GetChild("a"));
        UIPage *pageB = dynamic_cast<UIPage *>(top->GetChild("b"));
        UIWidget *glow = dynamic_cast<UIWidget *>(top->GetChild("glowFocused"));
        CHECK(top && pageA && pageB && glow);
        // the test keeps its own reference on the page: without it the workspace destructor's Detach(0) drops the count to 0 and destroys the page
        // (and the glow child), and the checks after `delete ws` would read freed memory (seen as an intermittent refcount failure)
        top->Attach(nullptr);
        const unsigned short refsBefore = top->GetRefCount();

        CuiWorkspace *ws = new CuiWorkspace(*top, true);
        CuiWorkspace::setGameWorkspace(ws);
        CHECK(CuiWorkspace::getGameWorkspace() == ws);
        CHECK(CuiMediatorHost::services().getGameWorkspace() == static_cast<CuiWorkspaceHost *>(ws));
        CHECK_EQ(top->GetRefCount(), refsBefore + 1);                       // page->Attach(0)
        CHECK(!ws->getEnabled());
        CHECK(glow->GetRefCount() >= 1 && !glow->IsVisible());             // glowFocused: Attach(0), SetVisible(false)
        CHECK(ws->getGlowFocused() == glow);
        CuiWorkspaceGlassPane *glass = ws->getGlassPane();
        CHECK(glass && glass->GetParent() == top && glass->GetName() == "GlassPane");
        CHECK(glass->GetSize() == top->GetSize());                          // SetSize(page size)
        CHECK(!glass->GetsInput());                                         // GetsInput "false"
        CHECK(top->GetChild("GlassPane") == glass);
        CHECK(glass->IsA(TUIWidget) && glass->IsA(TUIObject) && !glass->IsA(TUIPage));
        CHECK_EQ(ws->getOpacityEnabled(), 1.0f);
        CHECK_EQ(ws->getOpacityDisabled(), 1.0f);
        CHECK(ws->canAddOrRemoveMediator());

        // addMediator
        TestMediator *a = new TestMediator("A", *pageA);
        TestMediator *b = new TestMediator("B", *pageB);
        CHECK(!ws->hasMediator(*a));
        ws->addMediator(*a);
        ws->addMediator(*b);
        CHECK(ws->hasMediator(*a) && ws->hasMediator(*b));
        CHECK_EQ(a->getRefCount(), 1);                                      // fetch()
        CHECK(a->getContainingWorkspace() == static_cast<CuiWorkspaceHost *>(ws));
        CHECK(pageA->IsTabRoot());
        bool applyFlag = false;
        float relMin = 0.0f;
        CHECK(pageA->GetPropertyBoolean(UIWidget::PropertyName::TextOpacityRelativeApply, applyFlag) && applyFlag);
        CHECK(pageA->GetPropertyFloat(UIWidget::PropertyName::TextOpacityRelativeMin, relMin) && relMin == 1.0f);
        CHECK(!a->isEnabled());                                             // toggleMediatorsEnabled: setEnabled(pointerVisible == false)
        CHECK_EQ(pageA->GetOpacity(), 1.0f);
        CHECK(ws->findMediatorByPage(*pageA) == a && ws->findMediatorByPage(*pageB) == b);
        CHECK(ws->findMediatorByType(typeid(TestMediator)) != nullptr);
        CHECK(ws->findMediatorByType(typeid(CuiMediator)) == nullptr);                               // exact type compare
        CHECK_EQ(ws->getMediators().size(), static_cast<size_t>(2));

        // a mediator whose page lives elsewhere is moved below the workspace page (InsertChildAfter(page, null))
        UIPage *elsewhere = loadPage("<Page Name='else'><Page Name='c' Size='20,20'/></Page>", nullptr);
        UIPage *pageC = dynamic_cast<UIPage *>(elsewhere->GetChild("c"));
        TestMediator *c = new TestMediator("C", *pageC);
        ws->addMediator(*c);
        CHECK(pageC->GetParent() == top && elsewhere->GetChild("c") == nullptr);
        CHECK(top->GetChildrenRef().front() == pageC);                      // InsertChildAfter(x, nullptr) puts it first

        // focus and the per-frame raise
        ws->setEnabled(true);                                               // a disabled workspace keeps its mediators closed
        a->activate();
        b->activate();
        CHECK(a->isActive() && b->isActive());
        ws->focusMediator(*b, true);
        CHECK(ws->getRaiseMediator() == b && b->getRefCount() == 2);        // fetched
        ws->Notify(nullptr, nullptr, UINotification::ObjectChanged);
        CHECK(ws->getRaiseMediator() == nullptr);                           // raise done, released
        CHECK_EQ(b->getRefCount(), ws->getFocusMediator() == b ? 2 : 1);   // the workspace's own reference + the one updateGlow takes for the glow target
        // MoveChild(Top) puts B's page at the front of the child list; updateGlow then picks the first active page it meets
        CHECK(top->GetChildrenRef().front() == pageB || top->GetChildrenRef().back() == pageB);
        CHECK(ws->getFocusMediator() != nullptr);
        CuiMediator *const focused = ws->getFocusMediator();
        CHECK(glow->IsVisible());
        // glow rect: page size + 4, location - 2
        CHECK(glow->GetSize() == UISize(focused->getPage().GetSize().x + 4, focused->getPage().GetSize().y + 4));
        CHECK(glow->GetLocation() == UIPoint(focused->getPage().GetLocation().x - 2, focused->getPage().GetLocation().y - 2));
        focused->setShowFocusedGlowRect(false);
        ws->updateGlowRect();
        CHECK(!glow->IsVisible());
        focused->setShowFocusedGlowRect(true);

        // updateGlow: a sticky mediator is never the glow target; a popup-help mediator is skipped through the hook
        ws->updateGlow();
        CHECK(ws->getFocusMediator() == focused);
        CuiWorkspace::hooks().isPopupHelpMediator = [&](const CuiMediator &m) { return &m == a || &m == b; };
        ws->updateGlow();
        CHECK(ws->getFocusMediator() == nullptr && !glow->IsVisible());     // the only active mediators are popup help ones
        CuiWorkspace::hooks() = CuiWorkspace::Hooks();
        a->setStickyVisible(true);
        b->setStickyVisible(true);
        ws->updateGlow();
        CHECK(ws->getFocusMediator() == nullptr && !glow->IsVisible());
        a->setStickyVisible(false);
        b->setStickyVisible(false);
        ws->updateGlow();
        CHECK(ws->getFocusMediator() != nullptr);

        // focusing a mediator of another parent only warns
        FoundationDebug::resetWarningCount();
        UIPage *pageD = loadPage("<Page Name='d'><Page Name='dd'/></Page>", "dd");
        TestMediator *d = new TestMediator("D", *pageD);
        ws->focusMediator(*d, true);
        CHECK_EQ(FoundationDebug::getWarningCount(), 1);
        CHECK(ws->getRaiseMediator() == nullptr);
        d->fetch();
        d->release();

        // focusTopMediator
        CuiMediator *const topMediator = ws->focusTopMediator(nullptr);
        CHECK(topMediator != nullptr && ws->getRaiseMediator() == topMediator);
        ws->cancelFocusForMediator(*topMediator);
        CHECK(ws->getRaiseMediator() == nullptr);
        CuiMediator *const second = ws->focusTopMediator(topMediator);
        CHECK(second != nullptr && second != topMediator);
        ws->cancelFocusForMediator(*second);

        // opacities
        ws->updateOpacities(0.5f, 0.25f);
        CHECK_EQ(pageA->GetOpacity(), 0.25f);                               // disabled
        a->setEnabled(true);
        ws->updateOpacities(0.5f, 0.25f);
        CHECK(pageA->IsEnabled() && pageA->GetOpacity() == 0.5f);
        CHECK(ws->getOpacityEnabled() == 0.5f && ws->getOpacityDisabled() == 0.25f);

        // removeMediator
        CuiMediator *const beforeFocus = ws->getFocusMediator();
        CHECK(beforeFocus != nullptr);
        ws->removeMediator(*c);
        CHECK(!ws->hasMediator(*c) && c->getContainingWorkspace() == nullptr);
        CHECK_EQ(c->getRefCount(), 0);                                      // fetch (addMediator) undone
        c->setContainingWorkspace(nullptr);

        // ---- teardown through the destructor: mediators are released, their workspace pointer cleared
        a->setStickyVisible(false);
        const int refA = a->getRefCount();
        CHECK_EQ(refA, 1);
        delete ws;
        CHECK(CuiWorkspace::getGameWorkspace() == nullptr);
        CHECK(a->getContainingWorkspace() == nullptr && b->getContainingWorkspace() == nullptr);
        CHECK_EQ(a->getRefCount(), 0);
        CHECK_EQ(top->GetRefCount(), refsBefore);                           // page->Detach(0)
        CHECK(!glow->IsVisible());
        CuiMediator::garbageCollect(true);
        top->Detach(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testWorkspaceGeometry()
    {
        std::printf("-- CuiWorkspace: edge snapping\n");
        resetWorld();
        UIPage *top = loadPage(kDoc, nullptr);
        UIPage *pageA = dynamic_cast<UIPage *>(top->GetChild("a"));
        UIPage *pageB = dynamic_cast<UIPage *>(top->GetChild("b"));
        CuiWorkspace ws(*top, false);
        TestMediator *a = new TestMediator("A", *pageA);
        TestMediator *b = new TestMediator("B", *pageB);
        ws.addMediator(*a);
        ws.addMediator(*b);
        ws.setEnabled(true);
        a->activate();                                                      // the constructor hides the page; only visible, input taking pages count
        b->activate();
        CHECK(pageA->IsVisible() && pageB->IsVisible());

        // findClosestWidgetEdges: B is the only other window.  Horizontal overlap with B: closest.bottom := B.top (|100-200| < |600-200|); closest.top stays
        // (|200-100| < |0-100| is false).  Vertical overlap: closest.left := B.right (|600-310| < |0-310|), closest.right := B.left (|400-510| < |800-510|).
        const UIRect target1(310, 100, 510, 200);
        const UIRect edges1 = ws.findClosestWidgetEdges(pageA, target1);
        CHECK(edges1 == UIRect(600, 0, 400, 100));
        // without a context the window itself is a neighbour too (A: right 300 -> left edge candidate)
        const UIRect edges2 = ws.findClosestWidgetEdges(nullptr, target1);
        CHECK(edges2.left == 300 || edges2.left == 600);                    // the mediator set iterates in pointer order: A (right edge 300) may or may not be seen first
        CHECK(edges2.right == 400);
        CHECK(edges2.top == 0 && edges2.bottom == 100);

        // a page that fills the workspace is ignored
        UIPage *full = loadPage("<Page Name='f' Size='800,600' Visible='true' GetsInput='true'/>", nullptr);
        TestMediator *fm = new TestMediator("F", *full);
        ws.addMediator(*fm);
        fm->activate();
        CHECK(ws.findClosestWidgetEdges(pageA, target1) == edges1);
        // an invisible one too
        pageB->SetVisible(false);
        CHECK(ws.findClosestWidgetEdges(pageA, target1) == UIRect(0, 0, 800, 600));
        pageB->SetVisible(true);

        // pushRectToWindowEdges: 16 pixel attraction + the workspace border
        const UIRect all(0, 0, 800, 600);
        CHECK(ws.pushRectToWindowEdges(UIRect(12, 300, 212, 400), all) == UIRect(0, 300, 200, 400));           // left attraction (12 < 16)
        CHECK(ws.pushRectToWindowEdges(UIRect(590, 300, 792, 400), all) == UIRect(598, 300, 800, 400));        // right attraction (8 < 16)
        CHECK(ws.pushRectToWindowEdges(UIRect(300, 5, 500, 105), all) == UIRect(300, 0, 500, 100));            // top attraction
        CHECK(ws.pushRectToWindowEdges(UIRect(300, 500, 500, 590), all) == UIRect(300, 510, 500, 600));        // bottom: 590 >= 584 -> flush with the border
        CHECK(ws.pushRectToWindowEdges(UIRect(-30, 20, 170, 120), all) == UIRect(0, 20, 200, 120));            // left of the border: shifted in, width kept
        CHECK(ws.pushRectToWindowEdges(UIRect(300, 200, 500, 300), all) == UIRect(300, 200, 500, 300));        // nothing near
        CHECK(ws.pushRectToWindowEdges(UIRect(300, 200, 500, 300), UIRect(0, 0, 505, 600)) == UIRect(305, 200, 505, 300));     // another window's left edge 5 away

        // autoPositionMovingRect with a context applies the result through SetRect
        const UIRect moved = ws.autoPositionMovingRect(pageA, UIRect(12, 300, 212, 400), false);
        CHECK(moved == UIRect(0, 300, 200, 400));
        CHECK(rectOf(pageA) == UIRect(0, 300, 200, 400));
        // squash keeps the result inside the requested rect: left = max(0, 12), right = min(200, 212)
        const UIRect squashed = ws.autoPositionMovingRect(pageA, UIRect(12, 300, 212, 400), true);
        CHECK(squashed == UIRect(12, 300, 200, 400));
        CHECK(rectOf(pageA) == UIRect(12, 300, 200, 400));
        CHECK(ws.autoPositionMovingRect(nullptr, UIRect(12, 300, 212, 400), false) == UIRect(0, 300, 200, 400));      // no context: only computed

        // OnWidgetRectChanging: a pure move (same size) is snapped in place, a resize is left alone
        UIRect request(15, 250, 215, 350);
        ws.OnWidgetRectChanging(pageA, request);                            // size of A is now 188 x 100: not a move
        CHECK(request == UIRect(15, 250, 215, 350));
        pageA->SetRect(UIRect(300, 250, 500, 350));
        UIRect move(10, 250, 210, 350);
        ws.OnWidgetRectChanging(pageA, move);
        CHECK(move == UIRect(0, 250, 200, 350));

        // positionMediator
        ws.positionMediator(*a, UIPoint(12, 300), false);
        CHECK(rectOf(pageA) == UIRect(0, 300, 200, 400));
        UIManager::gUIManager().SetMouseLocation(UIPoint(590, 20));
        ws.positionMediator(*a);                                           // at the pointer; 590+200 beyond the border -> flush right
        CHECK(rectOf(pageA) == UIRect(600, 20, 800, 120));

        // maximize / restore / close
        pageA->SetRect(UIRect(100, 100, 300, 200));
        a->setRestoreRect(UIRect(100, 100, 300, 200));
        ws.maximize(*a);
        CHECK(rectOf(pageA) == UIRect(0, 0, 800, 600));
        ws.restore(*a);
        CHECK(rectOf(pageA) == UIRect(100, 100, 300, 200));
        a->setState(CuiMediator::MS_closeable);
        a->setState(CuiMediator::MS_closeDeactivates);
        ws.close(*a);                                                       // closeDeactivates: stays a member, just deactivated
        CHECK(!a->isActive() && ws.hasMediator(*a));
        a->removeState(CuiMediator::MS_closeDeactivates);
        ws.close(*a);
        CHECK(!ws.hasMediator(*a) && pageA->GetParent() == nullptr);        // removed from the workspace and its page
        b->setState(CuiMediator::MS_closeable);
        b->removeState(CuiMediator::MS_closeable);
        ws.close(*b);                                                       // not closeable: nothing happens
        CHECK(ws.hasMediator(*b));
        ws.removeMediator(*b);
        ws.removeMediator(*fm);
        CuiMediator::garbageCollect(true);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testWorkspaceIcons()
    {
        std::printf("-- CuiWorkspace: iconify animation, icon dragging\n");
        resetWorld();
        UIPage *top = loadPage(kDoc, nullptr);
        UIPage *pageA = dynamic_cast<UIPage *>(top->GetChild("a"));
        CuiWorkspace ws(*top, false);
        TestMediator *a = new TestMediator("A", *pageA);
        ws.addMediator(*a);
        ws.setEnabled(true);
        a->activate();

        // no icon: iconify refuses and warns
        FoundationDebug::resetWarningCount();
        CHECK(!ws.iconifyMediator(*a));
        CHECK_EQ(FoundationDebug::getWarningCount(), 1);

        CuiWorkspaceIcon *icon = new CuiWorkspaceIcon(a);
        icon->SetRect(UIRect(0, 0, 32, 32));
        a->setIcon(icon, icon);
        CHECK(a->getIcon() == icon);
        CHECK(ws.iconifyMediator(*a));
        CHECK(icon->GetParent() == top && icon->IsVisible() && !pageA->IsVisible());
        CHECK(a->isIconified() && icon->getWorkspace() == &ws);
        CHECK_EQ(ws.getIconMediatorMap().size(), static_cast<size_t>(1));
        CHECK(ws.getIconMediatorMap().begin()->first == icon && ws.getIconMediatorMap().begin()->second == a);
        CHECK_EQ(ws.getIconAnimations().size(), static_cast<size_t>(1));
        CHECK(ws.getIconAnimations()[0].curRect == UIRect(100, 100, 300, 200) && ws.getIconAnimations()[0].endRect == UIRect(0, 0, 32, 32));

        // each frame the rectangle moves a third (truncated toward zero) of the way: hand-derived (see the table in the test source)
        static const int expected[14][4] = { { 67, 67, 211, 144 }, { 45, 45, 152, 107 }, { 30, 30, 112, 82 }, { 20, 20, 86, 66 }, { 14, 14, 68, 55 },
                                              { 10, 10, 56, 48 }, { 7, 7, 48, 43 },     { 5, 5, 43, 40 },     { 4, 4, 40, 38 },   { 3, 3, 38, 36 },
                                              { 2, 2, 36, 35 },   { 2, 2, 35, 34 },     { 2, 2, 34, 34 } };
        CuiWorkspaceGlassPane *glass = ws.getGlassPane();
        RecordingCanvas canvas(UISize(800, 600));
        for (int frame = 0; frame < 13; ++frame)
        {
            ws.Notify(nullptr, nullptr, UINotification::ObjectChanged);
            CHECK_EQ(ws.getIconAnimations().size(), static_cast<size_t>(1));
            const UIRect expectedRect(expected[frame][0], expected[frame][1], expected[frame][2], expected[frame][3]);
            CHECK(ws.getIconAnimations()[0].curRect == expectedRect);
            CHECK(!glass->getRects().empty() && glass->getRects().back() == expectedRect);
            glass->Render(canvas);                                          // one fill per rectangle, then the list is emptied
            CHECK(glass->getRects().empty());
        }
        CHECK_EQ(canvas.records.size(), static_cast<size_t>(13));
        CHECK(canvas.records[0].find("CLEAR 32001464") == 0);               // {50, 0, 20, 100}
        CHECK(canvas.records[0].find("r=67,67,211,144") != std::string::npos);
        ws.Notify(nullptr, nullptr, UINotification::ObjectChanged);          // 14th frame: all four deltas are 0 -> one last rectangle, then the entry goes
        CHECK(ws.getIconAnimations().empty());
        CHECK(glass->getRects().size() == 1 && glass->getRects()[0] == UIRect(2, 2, 34, 34));
        glass->Render(canvas);

        // icon messages: left mouse down starts a drag, move drags it, left mouse up ends it
        UIMessage down;
        down.Type = UIMessage::LeftMouseDown;
        down.MouseCoords = UIPoint(5, 6);
        icon->SetLocation(UIPoint(96, 0), false);
        CHECK(icon->ProcessMessage(down));
        CHECK(icon->isMouseDown() && icon->getMouseDownLocation() == UIPoint(5, 6) && icon->getOriginalLocation() == UIPoint(96, 0));
        UIMessage move;
        move.Type = UIMessage::MouseMove;
        move.MouseCoords = UIPoint(105, 56);                                // +100, +50 from the press
        CHECK(icon->ProcessMessage(move));
        CHECK(icon->GetLocation() == UIPoint(192, 0));                      // moveIcon((96,0)+(100,50)=(196,50)) -> slope 0.75*196=147, y 50 <= 147 -> top edge, x 192
        UIMessage up;
        up.Type = UIMessage::LeftMouseUp;
        CHECK(!icon->ProcessMessage(up));
        CHECK(!icon->isMouseDown());
        CHECK(!icon->ProcessMessage(move));                                  // no drag any more
        UIMessage key;
        key.Type = UIMessage::KeyDown;
        CHECK(!icon->ProcessMessage(key));                                   // not a mouse message

        // moveIcon: every table entry is hand-derived (slope = height / width = 0.75; the y or x coordinate snaps to the nearest border diagonal)
        struct Move { int x, y, ex, ey; };
        static const Move moves[] = { { 100, 50, 96, 0 }, { 700, 300, 768, 288 }, { 10, 300, 0, 288 }, { 400, 590, 384, 544 }, { 0, 0, 0, 0 }, { 799, 599, 768, 544 } };
        for (size_t i = 0; i < sizeof(moves) / sizeof(moves[0]); ++i)
        {
            ws.moveIcon(*icon, UIPoint(moves[i].x, moves[i].y));
            CHECK(icon->GetLocation() == UIPoint(moves[i].ex, moves[i].ey));
        }

        // OnMessage: double click on the icon restores the window; left mouse down on a window page picks it as the raise mediator
        UIMessage dbl;
        dbl.Type = UIMessage::LeftMouseDoubleClick;
        CHECK(ws.OnMessage(icon, dbl));                                     // the icon is a child of the workspace page: everything is accepted there
        CHECK(a->isIconified());
        CHECK(!icon->ProcessMessage(dbl));                                  // the icon restores its own mediator
        CHECK(!a->isIconified() && !icon->IsVisible() && a->isActive() && pageA->IsVisible());
        UIMessage click;
        click.Type = UIMessage::RightMouseDown;
        const int refsBeforeClick = a->getRefCount();
        CHECK(ws.OnMessage(pageA, click));
        CHECK(ws.getRaiseMediator() == a && a->getRefCount() == refsBeforeClick + 1);
        ws.cancelFocusForMediator(*a);
        CHECK(a->getRefCount() == refsBeforeClick);
        // an icon that is NOT a child of the workspace page: a double click is handled by the workspace (second branch)
        icon->GetParent()->RemoveChild(icon);
        CHECK(ws.iconifyMediator(*a));                                      // re-adds the icon; iconify again
        icon->GetParent()->RemoveChild(icon);                               // detach it again and double click through the workspace
        CHECK(icon->GetParent() == nullptr);
        CHECK(!ws.OnMessage(icon, dbl));
        CHECK(!a->isIconified() && !icon->IsVisible());
        CHECK(ws.OnMessage(icon, click));                                   // not on the page, not a double click: true

        ws.removeMediator(*a);
        CuiMediator::garbageCollect(true);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testWorkspaceEnabledStates()
    {
        std::printf("-- CuiWorkspace: enabled states\n");
        resetWorld();
        UIPage *top = loadPage(kDoc, nullptr);
        UIPage *pageA = dynamic_cast<UIPage *>(top->GetChild("a"));
        UIPage *pageB = dynamic_cast<UIPage *>(top->GetChild("b"));
        CuiWorkspace ws(*top, true);
        TestMediator *a = new TestMediator("A", *pageA);
        TestMediator *b = new TestMediator("B", *pageB);
        ws.addMediator(*a);
        ws.addMediator(*b);
        ws.setEnabled(true);                                                 // force: nobody was marked wasVisible, so nobody changes
        a->activate();
        b->activate();
        b->setStickyVisible(true);
        CHECK(ws.getEnabled() && a->isActive() && b->isActive() && !a->isEnabled());

        // the pointer is not active (no CuiIoWin): pointerVisible == false.  force == false: every active, non sticky mediator is deactivated and remembered
        ws.updateMediatorEnabledStates(false);
        CHECK(!a->isActive() && a->wasVisible());
        CHECK(b->isActive());                                                // sticky while the workspace is enabled
        ws.setEnabled(false);                                                // updateMediatorEnabledStates(false): the workspace is off -> sticky ones too
        CHECK(!b->isActive() && b->wasVisible());
        // enabling again (force): wasVisible mediators come back only if sticky
        ws.setEnabled(true);
        CHECK(!a->isActive() && b->isActive());
        CHECK(ws.canAddOrRemoveMediator());

        // receiveMessage: a POINTER_INPUT_TOGGLED message refreshes the states unless the radial menu hack is on
        MessageDispatch::Emitter emitter;
        MessageDispatch::MessageBase toggled(CuiIoWin::Messages::POINTER_INPUT_TOGGLED);
        a->activate();
        a->setWasVisible(false);
        ws.receiveMessage(emitter, MessageDispatch::MessageBase("other"));   // other messages are ignored
        CHECK(a->isActive());
        ws.receiveMessage(emitter, toggled);                                 // false branch: !pointerVisible -> deactivate the non sticky
        CHECK(!a->isActive());
        ws.removeMediator(*a);
        ws.removeMediator(*b);
        CuiMediator::garbageCollect(true);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    try
    {
        testWorkspaceBasics();
        testWorkspaceGeometry();
        testWorkspaceIcons();
        testWorkspaceEnabledStates();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 1;
    }
    std::printf("hud_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
