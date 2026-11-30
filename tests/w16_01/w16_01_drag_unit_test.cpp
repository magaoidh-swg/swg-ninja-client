// w16_01_drag_unit_test -- the UI library side of the drag and drop, with expectations derived by hand:
//   UIWidget::ParseDragList / AcceptsDragType (white space and ',' separate, ' and " quote, the drag type compared ignoring ASCII case, equal lengths)
//   UIWidget::GetCustomDragWidget (offset = -point; a parentless custom widget centred on the pointer, one in the tree keeps its place; clamped into [-size, 0];
//                                           no custom widget: the widget itself)
//   UIWidget::IsDropOk (the DropFlagOk bit)
//   UIManager::SetDragEcho (the offset clamp), Render (the echo drawn at pointer + offset, clipped to its size, opacity 0.5 / alpha 0x7f, its colour,
//                                    scrolled; not drawn with ShowDragEcho off or the cursor off), the drag cursor (good / bad)
//   UIManager::Update (the hover press: a drag resting 50 ticks on an auto-press button presses it once; a button without AutoPressByDrag is not pressed)
//   UIManager::Notify (the deferred context pops run through the context stack hook; UIPage::UpdateUnderMouse once per time stamp)
//   UIPage::UpdateUnderMouse (visible / enabled / input children hit tested in list order, an absorbing hit ends the search, pages recurse)
//   UIManager::SetDrawCursor, SetDragButton (the right button drags)
#include "TestHarness.h"

#include "UIButton.h"
#include "UICanvas.h"
#include "UIClock.h"
#include "UICursor.h"
#include "UIEventCallback.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIPage.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    UIString W(const char *s) { return UIUnicode::narrowToWide(s); }

    class ProbeCanvas : public UICanvas
    {
    public:
        ProbeCanvas() : UICanvas(UISize(800, 600)) {}
        virtual UIBaseObject *Clone() const { return nullptr; }
    };

    // a page that records the canvas state it is drawn under
    class EchoPage : public UIPage
    {
    public:
        mutable int renders = 0;
        mutable UIPoint translation;
        mutable UIRect clip;
        mutable float opacity = 0.0f;
        mutable UIColor color;
        virtual void Render(UICanvas &canvas) const
        {
            ++renders;
            translation = canvas.GetTranslation();
            clip = canvas.GetClipRaw();
            opacity = canvas.GetOpacity();
            color = canvas.GetColor();
        }
    };

    struct CursorProbe : public UICursorInterface
    {
        int calls = 0;
        UICursor *cursor = nullptr;
        virtual void render(UITime, UICursor *c, UICanvas &, const UIPoint &)
        {
            ++calls;
            cursor = c;
        }
    };

    struct PressCounter : public UIEventCallback
    {
        int presses = 0;
        virtual void OnButtonPressed(UIWidget *) { ++presses; }
    };

    UIPage *page(const char *name, UIPage *parent, int x, int y, int w, int h)
    {
        UIPage *const p = new UIPage;
        p->SetName(name);
        p->SetLocation(UIPoint(x, y), false);
        p->SetSize(UISize(w, h));
        if (parent)
            parent->AddChild(p);
        return p;
    }

    UIMessage mouse(UIMessage::MessageType type, int x, int y, bool leftHeld)
    {
        UIMessage m;
        m.Type = type;
        m.MouseCoords = UIPoint(x, y);
        m.Modifiers.LeftMouseDown = leftHeld;
        return m;
    }

    unsigned long g_now = 5000;

    void testDragLists()
    {
        std::printf("-- ParseDragList / AcceptsDragType\n");
        std::vector<UIString> out;
        UIWidget::ParseDragList(W(" GameObject,Command ,, 'Mac ro'\t\"x,y\"z"), out);
        CHECK_EQ(out.size(), static_cast<size_t>(4));
        if (out.size() == 4)
        {
            CHECK(out[0] == W("GameObject"));
            CHECK(out[1] == W("Command"));
            CHECK(out[2] == W("Mac ro"));
            CHECK(out[3] == W("x,yz"));                                      // the quoted part and what follows it up to the next separator are one item
        }
        out.clear();
        UIWidget::ParseDragList(W("'unterminated, a"), out);                  // an open quote takes the rest verbatim
        CHECK(out.size() == 1 && out[0] == W("unterminated, a"));
        out.clear();
        UIWidget::ParseDragList(W(""), out);
        CHECK(out.empty());

        UIPage *const p = page("p", nullptr, 0, 0, 10, 10);
        p->Attach(nullptr);
        CHECK(!p->AcceptsDragType(W("Command")));                             // no DragAccepts property
        p->SetProperty(UIWidget::PropertyName::DragAccepts, W("GameObject, command"));
        CHECK(p->AcceptsDragType(W("Command")));                              // case is ignored
        CHECK(p->AcceptsDragType(W("GAMEOBJECT")));
        CHECK(!p->AcceptsDragType(W("Game")));                                // the lengths must match
        CHECK(!p->AcceptsDragType(W("")));
        CHECK(!p->AcceptsDragType(W("Macro")));
        p->SetProperty(UIWidget::PropertyName::DragAccepts, W("'Mac ro'"));
        CHECK(p->AcceptsDragType(W("mac RO")));
        // IsDropOk [53]: the DropFlagOk bit (on in a new widget: the constructor's attribute bits hold 0x1000)
        CHECK(p->IsDropOk(*p, W("x"), UIPoint(0, 0)));
        p->SetDropFlagOk(false);
        CHECK(!p->IsDropOk(*p, W("x"), UIPoint(0, 0)));
        p->SetDropFlagOk(true);
        CHECK(p->IsDropOk(*p, W("x"), UIPoint(0, 0)));
        p->Detach(nullptr);
    }

    void testCustomDragWidget()
    {
        std::printf("-- GetCustomDragWidget\n");
        UIPage *const root = page("root", nullptr, 0, 0, 400, 300);
        root->Attach(nullptr);
        UIPage *const src = page("src", root, 100, 50, 60, 40);
        UIPoint offset(99, 99);
        CHECK(src->GetCustomDragWidget(UIPoint(10, 7), offset) == src);      // no custom widget: the widget itself, offset = -point
        CHECK(offset.x == -10 && offset.y == -7);

        UIPage *const icon = page("icon", nullptr, 0, 0, 31, 21);              // parentless: centred on the pointer (31 / 2 = 15, 21 / 2 = 10)
        icon->Attach(nullptr);
        src->SetCustomDragWidget(icon);
        CHECK(src->GetCustomDragWidget(UIPoint(10, 7), offset) == icon);
        CHECK(offset.x == -15 && offset.y == -10);

        // in the tree at (300, 200) size 20 x 10: offset = -point - ((world + size / 2) - this world) = -10 - (310 - 100), -7 - (205 - 50) -> clamped to -size
        UIPage *const placed = page("placed", root, 300, 200, 20, 10);
        src->SetCustomDragWidget(placed);
        CHECK(src->GetCustomDragWidget(UIPoint(10, 7), offset) == placed);
        CHECK(offset.x == -20 && offset.y == -10);
        // in the tree left / above the source: positive offsets clamp to 0
        UIPage *const before = page("before", root, 10, 5, 20, 10);
        src->SetCustomDragWidget(before);
        CHECK(src->GetCustomDragWidget(UIPoint(10, 7), offset) == before);    // -10 - (20 - 100) = 70 -> 0; -7 - (10 - 50) = 33 -> 0
        CHECK(offset.x == 0 && offset.y == 0);
        // inside the clamp range: kept
        UIPage *const near = page("near", root, 95, 45, 40, 40);
        src->SetCustomDragWidget(near);
        CHECK(src->GetCustomDragWidget(UIPoint(10, 7), offset) == near);      // -10 - (115 - 100) = -25; -7 - (65 - 50) = -22
        CHECK(offset.x == -25 && offset.y == -22);
        src->SetCustomDragWidget(nullptr);
        icon->Detach(nullptr);
        root->Detach(nullptr);
    }

    void testEchoAndRender()
    {
        std::printf("-- the drag start, SetDragEcho, Render (the echo), DragOver / DragEnd counts\n");
        UIManager &m = UIManager::gUIManager();
        UIPage *const root = page("root", nullptr, 0, 0, 800, 600);
        root->Attach(nullptr);
        UIPage *const src = page("src", root, 100, 100, 50, 50);
        src->SetDragable(true);
        EchoPage *const echo = new EchoPage;
        echo->Attach(nullptr);
        echo->SetName("echo");
        echo->SetSize(UISize(40, 30));
        echo->SetScrollExtent(UISize(100, 100));
        echo->SetScrollLocation(UIPoint(3, 4));
        echo->SetColor(UIColor(10, 20, 30, 200));
        echo->SetProperty(UIWidget::PropertyName::DragType, W("A"));
        src->SetCustomDragWidget(echo);
        UIPage *const dst = page("dst", root, 400, 100, 100, 100);
        dst->SetProperty(UIWidget::PropertyName::DragAccepts, W("a"));
        dst->SetDropFlagOk(true);
        m.SetRootPage(root);
        m.SetDrawCursor(true);
        m.ProcessMessage(mouse(UIMessage::MouseMove, 1, 1, false));

        const int countBefore = m.GetDragCounter();
        m.ProcessMessage(mouse(UIMessage::LeftMouseDown, 110, 110, true));
        CHECK(m.GetMouseDownControl() == src);
        CHECK(m.IsAttemptingToDrag());
        m.ProcessMessage(mouse(UIMessage::MouseMove, 113, 114, true));         // exactly the threshold (5): nothing
        CHECK(!m.GetDragObject());
        m.ProcessMessage(mouse(UIMessage::MouseMove, 114, 114, true));
        CHECK(m.GetDragObject() == echo && m.GetDragSource() == src);
        CHECK_EQ(m.GetDragCounter(), countBefore + 1);
        CHECK(!m.GetMouseDownControl());
        // the parentless echo is centred: offset (-20, -15), inside [-40, 0] x [-30, 0]
        CHECK(m.getDragEchoOffset().x == -20 && m.getDragEchoOffset().y == -15);
        CHECK(!m.IsDragGood());

        ProbeCanvas canvas;
        canvas.SetOpacity(1.0f);
        m.Render(canvas);
        CHECK_EQ(echo->renders, 1);
        // translation: pointer + offset, then minus the scroll location; clip: the echo's size at pointer + offset; opacity 0.5 (alpha 0x7f), the echo's rgb
        CHECK(echo->translation.x == 114 - 20 - 3 && echo->translation.y == 114 - 15 - 4);
        CHECK(echo->clip.left == 94 && echo->clip.top == 99 && echo->clip.right == 134 && echo->clip.bottom == 129);
        CHECK(echo->opacity == 0.5f);
        CHECK(echo->color.r == 10 && echo->color.g == 20 && echo->color.b == 30 && echo->color.a == 0x7f);
        CHECK(canvas.GetTranslation().x == 0 && canvas.GetTranslation().y == 0);   // the state is popped
        CHECK(canvas.GetOpacity() == 1.0f);

        m.ShowDragEcho(false);
        m.Render(canvas);
        CHECK_EQ(echo->renders, 1);
        m.ShowDragEcho(true);
        m.SetDrawCursor(false);                                               // the system cursor mode draws nothing of the drag
        m.Render(canvas);
        CHECK_EQ(echo->renders, 1);
        CHECK(m.GetUpdateUnderMouse());                                       // on until the next Notify
        m.SetDrawCursor(true);

        // over the target: drag good -- the cursor is the target's good drag cursor; with the target refusing the drop, its bad one
        UICursor *const good = new UICursor;
        good->SetName("good");
        UICursor *const bad = new UICursor;
        bad->SetName("bad");
        root->AddChild(good);
        root->AddChild(bad);
        dst->SetProperty(UIWidget::PropertyName::DragGoodCursor, W("/good"));
        dst->SetProperty(UIWidget::PropertyName::DragBadCursor, W("/bad"));
        root->Link();
        CursorProbe probe;
        m.SetCursorInterface(&probe);
        m.ProcessMessage(mouse(UIMessage::MouseMove, 450, 150, true));
        CHECK(m.IsDragGood());
        m.Render(canvas);
        CHECK(probe.calls == 1 && probe.cursor == good);
        dst->SetDropFlagOk(false);
        g_now += 50;
        m.Update();                                                           // drag good is worked out again under the still pointer
        CHECK(!m.IsDragGood());
        m.Render(canvas);
        CHECK(probe.calls == 2 && probe.cursor == bad);
        dst->SetDropFlagOk(true);
        g_now += 50;
        m.Update();
        CHECK(m.IsDragGood());
        m.SetCursorInterface(nullptr);
        m.ProcessMessage(mouse(UIMessage::LeftMouseUp, 450, 150, false));
        CHECK(!m.GetDragObject() && !m.GetDragSource() && !m.IsDragGood());
        CHECK(m.getDragEchoOffset().x == -20 && m.getDragEchoOffset().y == -15);   // SetDragEcho(0, 0, zero) keeps the old offset (only an echo sets it)

        // SetDragEcho clamps the offset into [-size, 0]
        m.SetDragEcho(src, echo, UIPoint(5, -77));
        CHECK(m.getDragEchoOffset().x == 0 && m.getDragEchoOffset().y == -30);
        m.SetDragEcho(nullptr, nullptr, UIPoint(0, 0));
        CHECK(!m.GetDragObject());

        m.SetRootPage(nullptr);
        src->SetCustomDragWidget(nullptr);
        echo->Detach(nullptr);
        root->Detach(nullptr);
    }

    void testHoverPress()
    {
        std::printf("-- the hover press of Update (+0x18 / +0x1c / +0x20)\n");
        UIManager &m = UIManager::gUIManager();
        UIManager::SetTimeSource([]() { return g_now; });
        UIPage *const root = page("root", nullptr, 0, 0, 800, 600);
        root->Attach(nullptr);
        UIPage *const src = page("src", root, 10, 10, 50, 50);
        src->SetDragable(true);
        UIButton *const button = new UIButton;
        button->SetName("button");
        button->SetLocation(UIPoint(300, 300), false);
        button->SetSize(UISize(60, 30));
        root->AddChild(button);
        UIButton *const plain = new UIButton;
        plain->SetName("plain");
        plain->SetLocation(UIPoint(500, 300), false);
        plain->SetSize(UISize(60, 30));
        plain->SetAutoPressByDrag(false);
        root->AddChild(plain);
        PressCounter counter;
        button->AddCallback(&counter);
        plain->AddCallback(&counter);
        m.SetRootPage(root);
        m.ProcessMessage(mouse(UIMessage::MouseMove, 1, 1, false));
        m.ProcessMessage(mouse(UIMessage::LeftMouseDown, 20, 20, true));
        m.ProcessMessage(mouse(UIMessage::MouseMove, 40, 40, true));
        CHECK(m.GetDragObject() == src);
        m.ProcessMessage(mouse(UIMessage::MouseMove, 310, 310, true));
        g_now += 100;                                                         // 6 ticks: the button becomes the widget under the mouse, the countdown restarts
        m.Update();
        CHECK(m.GetTooltipWidget() == button);
        CHECK_EQ(m.GetHoverPressCountdown(), 50);
        g_now += 500;                                                         // 30 ticks
        m.Update();
        CHECK_EQ(m.GetHoverPressCountdown(), 20);
        CHECK_EQ(counter.presses, 0);
        g_now += 400;                                                         // 24 ticks: down to 0, pressed once
        m.Update();
        CHECK_EQ(m.GetHoverPressCountdown(), 0);
        CHECK(m.GetHoverPressComplete());
        CHECK_EQ(counter.presses, 1);
        g_now += 1000;
        m.Update();
        CHECK_EQ(counter.presses, 1);
        // the button without AutoPressByDrag: the hover completes, nothing is pressed
        m.ProcessMessage(mouse(UIMessage::MouseMove, 510, 310, true));
        g_now += 100;
        m.Update();
        g_now += 1000;
        m.Update();
        CHECK(m.GetHoverPressComplete());
        CHECK_EQ(counter.presses, 1);
        m.ProcessMessage(mouse(UIMessage::LeftMouseUp, 510, 310, false));
        button->RemoveCallback(&counter);
        plain->RemoveCallback(&counter);
        m.SetRootPage(nullptr);
        root->Detach(nullptr);
    }

    void testUnderMouse()
    {
        std::printf("-- UIPage::UpdateUnderMouse and the Notify hover refresh\n");
        UIPage *const root = page("root", nullptr, 0, 0, 800, 600);
        root->Attach(nullptr);
        UIPage *const a = page("a", root, 0, 0, 200, 200);                    // first in the list: absorbs input
        a->SetAbsorbsInput(true);
        UIPage *const a1 = page("a1", a, 10, 10, 50, 50);
        UIPage *const b = page("b", root, 0, 0, 300, 300);                    // overlaps a, after it in the list
        UIPage *const c = page("c", root, 400, 0, 100, 100);
        c->SetEnabled(false);
        root->UpdateUnderMouse(UIPoint(20, 20));
        CHECK(root->IsUnderMouse() && a->IsUnderMouse() && a1->IsUnderMouse());
        CHECK(!b->IsUnderMouse());                                            // a absorbed the input
        CHECK(!c->IsUnderMouse());
        root->UpdateUnderMouse(UIPoint(250, 250));
        CHECK(!a->IsUnderMouse() && !a1->IsUnderMouse() && b->IsUnderMouse());
        root->UpdateUnderMouse(UIPoint(450, 50));                             // over the disabled page: not under the mouse
        CHECK(!c->IsUnderMouse() && !b->IsUnderMouse());
        // the scroll location of the page moves the test point (a out of the way)
        a->SetVisible(false);
        b->SetScrollExtent(UISize(600, 600));
        UIPage *const b1 = page("b1", b, 100, 100, 20, 20);
        b->SetScrollLocation(UIPoint(90, 90));
        root->UpdateUnderMouse(UIPoint(25, 25));                              // 90 + 25 - 100 = 15: inside b1
        CHECK(b->IsUnderMouse() && b1->IsUnderMouse());
        root->UpdateUnderMouse(UIPoint(40, 40));                              // 30: outside (HitTest takes 0 .. size inclusive)
        CHECK(b->IsUnderMouse() && !b1->IsUnderMouse());
        root->UpdateUnderMouse(UIPoint(30, 30));                              // 20: the edge is inside
        CHECK(b1->IsUnderMouse());
        b->SetScrollLocation(UIPoint(0, 0));
        root->UpdateUnderMouse(UIPoint(25, 25));
        CHECK(!b1->IsUnderMouse());
        root->UpdateUnderMouse(UIPoint(115, 115));
        CHECK(b1->IsUnderMouse());
        // an absorbing page in front hides what lies behind it
        a->SetVisible(true);
        root->UpdateUnderMouse(UIPoint(115, 115));
        CHECK(a->IsUnderMouse() && !b->IsUnderMouse() && !b1->IsUnderMouse());
        root->Detach(nullptr);
    }

    // the context stack hook of Notify: the deferred pops
    int g_pendingRuns = 0;
    UIPage *noContextPage() { return nullptr; }
    void noPop(UIWidget *) {}
    bool keystrokePops() { return true; }
    void setKeystrokePops(bool) {}
    void pendingPops() { ++g_pendingRuns; }

    void testNotifyTail()
    {
        std::printf("-- Notify: the deferred context pops and the hover refresh once per time stamp\n");
        UIManager &m = UIManager::gUIManager();
        UIManager::ContextStack stack = { &noContextPage, &noPop, &keystrokePops, &setKeystrokePops, &pendingPops };
        UIManager::SetContextStack(stack);
        UIPage *const root = page("root", nullptr, 0, 0, 800, 600);
        root->Attach(nullptr);
        UIPage *const a = page("a", root, 0, 0, 100, 100);
        m.SetRootPage(root);
        m.SetDrawCursor(true);
        m.ProcessMessage(mouse(UIMessage::MouseMove, 50, 50, false));
        // Update advances the UI clock (registered with the manager), whose notification runs Notify: the pending pops every time, the hover refresh once per
        // time stamp of Update (+0xdc)
        g_pendingRuns = 0;
        a->SetUnderMouse(false);
        g_now += 50;
        m.Update();
        CHECK(g_pendingRuns >= 1);
        CHECK(a->IsUnderMouse());                                             // refreshed under the pointer
        const int runs = g_pendingRuns;
        a->SetUnderMouse(false);
        m.Notify(nullptr, nullptr, UINotification::ObjectChanged);            // the same time stamp: not refreshed again, the pops run
        CHECK(!a->IsUnderMouse());
        CHECK_EQ(g_pendingRuns, runs + 1);
        // with the cursor off the refresh runs once more, then stops until DrawCursor(true)
        m.SetDrawCursor(false);
        g_now += 50;
        m.Update();
        CHECK(a->IsUnderMouse());
        CHECK(!m.GetUpdateUnderMouse());
        a->SetUnderMouse(false);
        g_now += 50;
        m.Update();
        CHECK(!a->IsUnderMouse());
        m.SetDrawCursor(true);
        CHECK(m.GetUpdateUnderMouse());
        g_now += 50;
        m.Update();
        CHECK(a->IsUnderMouse());
        UIManager::ContextStack none = { nullptr, nullptr, nullptr, nullptr, nullptr };
        UIManager::SetContextStack(none);
        m.SetRootPage(nullptr);
        root->Detach(nullptr);
    }

    void testDragButton()
    {
        std::printf("-- SetDragButton\n");
        UIManager &m = UIManager::gUIManager();
        CHECK_EQ(m.GetDragStartMessageType(), static_cast<int>(UIMessage::LeftMouseDown));
        CHECK_EQ(m.GetDragEndMessageType(), static_cast<int>(UIMessage::LeftMouseUp));
        UIPage *const root = page("root", nullptr, 0, 0, 800, 600);
        root->Attach(nullptr);
        UIPage *const src = page("src", root, 10, 10, 50, 50);
        src->SetDragable(true);
        m.SetRootPage(root);
        m.ProcessMessage(mouse(UIMessage::MouseMove, 1, 1, false));
        m.ProcessMessage(mouse(UIMessage::LeftMouseDown, 500, 500, true));   // the root is not dragable: the attempt flag goes off
        m.ProcessMessage(mouse(UIMessage::LeftMouseUp, 500, 500, false));
        CHECK(!m.IsAttemptingToDrag());
        m.SetDragButton(1);
        CHECK_EQ(m.GetDragStartMessageType(), static_cast<int>(UIMessage::RightMouseDown));
        m.ProcessMessage(mouse(UIMessage::LeftMouseDown, 20, 20, true));     // the left button no longer arms a drag
        CHECK(!m.IsAttemptingToDrag());
        m.ProcessMessage(mouse(UIMessage::LeftMouseUp, 20, 20, false));
        UIMessage down = mouse(UIMessage::RightMouseDown, 20, 20, false);
        down.Modifiers.RightMouseDown = true;
        m.ProcessMessage(down);
        CHECK(m.IsAttemptingToDrag());
        UIMessage moveLeft = mouse(UIMessage::MouseMove, 40, 40, true);       // the left button held: not the drag modifier
        m.ProcessMessage(moveLeft);
        CHECK(!m.GetDragObject());
        UIMessage moveRight = mouse(UIMessage::MouseMove, 45, 45, false);
        moveRight.Modifiers.RightMouseDown = true;
        m.ProcessMessage(moveRight);
        CHECK(m.GetDragObject() == src);
        m.ProcessMessage(mouse(UIMessage::RightMouseUp, 45, 45, false));     // the drop (DragCancel: no target)
        CHECK(!m.GetDragObject());
        m.SetDragButton(7);                                                   // none: message type 0x24
        CHECK_EQ(m.GetDragStartMessageType(), static_cast<int>(UIMessage::NumMessages));
        m.SetDragButton(0);
        m.SetRootPage(nullptr);
        root->Detach(nullptr);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    UIManager::SetTimeSource([]() { return g_now; });
    testDragLists();
    testCustomDragWidget();
    testEchoAndRender();
    testHoverPress();
    testUnderMouse();
    testNotifyTail();
    testDragButton();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
