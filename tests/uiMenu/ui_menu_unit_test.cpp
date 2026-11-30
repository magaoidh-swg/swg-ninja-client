// ui_menu_unit_test -- hand-derived expectations for the menu / tab classes (type ids and names read from the original's IsA / GetTypeName code, property
// name order from the original's GetPropertyNames, loader tag registration).
#include "TestHarness.h"

#include "UIButton.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIDropdownbox.h"
#include "UIDropdownboxStyle.h"
#include "UILoaderSetup.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIMenuContext.h"
#include "UIMenuSetup.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UIPopupMenuStyle.h"
#include "UIRadialMenu.h"
#include "UIRadialMenuStyle.h"
#include "UITabSet.h"
#include "UITabSetStyle.h"
#include "UITabbedPane.h"
#include "UITabbedPaneStyle.h"
#include "UITooltipStyle.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace
{
    bool hasName(const UIBaseObject &o, const char *name)
    {
        UIBaseObject::UIPropertyNameVector names;
        o.GetPropertyNames(names, false);
        for (size_t i = 0; i < names.size(); ++i)
            if (std::strcmp(names[i].c_str(), name) == 0)
                return true;
        return false;
    }

    template <class T> void typeChecks(const char *name, int id)
    {
        T *o = new T;
        CHECK_STR(o->GetTypeName(), name);
        CHECK(o->IsA(static_cast<UITypeID>(id)));
        CHECK(!o->IsA(static_cast<UITypeID>(0x7f)));
        UIBaseObject *c = o->Clone();
        CHECK_STR(c->GetTypeName(), name);
        c->Detach(0);
        o->Detach(0);
    }
}

int main()
{
    typeChecks<UIRadialMenuStyle>("RadialMenuStyle", 0x34);
    typeChecks<UIPopupMenuStyle>("PopupMenuStyle", 0x32);
    typeChecks<UITabbedPaneStyle>("TabbedPaneStyle", 0x3a);
    typeChecks<UITabSetStyle>("UITabSetStyle", 0x39);
    typeChecks<UIDropdownboxStyle>("DropdownboxStyle", 0x2d);
    typeChecks<UITooltipStyle>("TooltipStyle", 0x3d);
    typeChecks<UIRadialMenu>("RadialMenu", 0x1c);
    typeChecks<UIPopupMenu>("PopupMenu", 0x1a);
    typeChecks<UITabbedPane>("TabbedPane", 0x22);
    typeChecks<UITabSet>("UITabSet", 0x21);
    typeChecks<UIDropdownbox>("Dropdownbox", 0x12);

    // the dropdown box property list: its own seven names plus the widget's (the order is that of the sorted name set)
    {
        UIDropdownbox *d = new UIDropdownbox;
        const char *const own[] = { "DataSource", "OnSelect", "SelectedItemIndex", "Style", "RowTemplate", "OpenSound", "CloseSound" };
        for (size_t k = 0; k < 7; ++k)
            CHECK(hasName(*d, own[k]));
        CHECK(!hasName(*d, "SelectedItem"));
        CHECK(d->SetProperty(UILowerString("SelectedItemIndex"), UIUnicode::narrowToWide("3")));
        CHECK_EQ(d->GetSelectedItemIndex(), 3);
        UIString v;
        CHECK(d->GetProperty(UILowerString("SelectedItemIndex"), v));
        CHECK(v == UIUnicode::narrowToWide("3"));
        CHECK(!d->GetProperty(UILowerString("Style"), v));   // no style set
        CHECK(!d->SetProperty(UILowerString("SelectedItem.Text"), UIUnicode::narrowToWide("x")));   // no data source: the forwarded write fails
        CHECK(d->GetPopupListbox() == nullptr);
        d->Detach(0);
    }
    {
        UIRadialMenu *r = new UIRadialMenu;
        CHECK(hasName(*r, "RadialCenterMargin"));
        CHECK(hasName(*r, "PopupDataNamespace"));
        UIPopupMenu *p = new UIPopupMenu;
        CHECK(hasName(*p, "DataSource"));
        CHECK(hasName(*p, "Style"));
        UITabSet *t = new UITabSet;
        CHECK(hasName(*t, "Style"));
        CHECK_EQ(t->GetChildCount(), 0u);
        CHECK(t->GetActivePage() == nullptr);
        r->Detach(0);
        p->Detach(0);
        t->Detach(0);
    }

    // tab set: pages become tabs, the first added becomes active; selecting another switches
    {
        UITabSet *t = new UITabSet;
        UIPage *a = new UIPage, *b = new UIPage;
        a->SetName("a");
        b->SetName("b");
        CHECK(t->AddChild(a));
        CHECK(t->AddChild(b));
        CHECK_EQ(t->GetChildCount(), 2u);
        CHECK(t->GetChild("b") == b);
        CHECK(!t->AddChild(new UIData));   // only pages (rejects the rest)
        t->SelectChild(b);
        CHECK(t->GetActivePage() == b);
        CHECK(t->RemoveChild(b));
        CHECK_EQ(t->GetChildCount(), 1u);
        t->Detach(0);
    }

    // loader tags: install is idempotent and registers one factory per class of the package
    {
        UIMenuSetup::install();
        const size_t n = UILoaderSetup::registeredExtensions().size();
        UIMenuSetup::install();
        CHECK_EQ(UILoaderSetup::registeredExtensions().size(), n);
        CHECK(n >= 11);
        bool found = false;
        for (size_t i = 0; i < n; ++i)
            if (std::strcmp(UILoaderSetup::registeredExtensions()[i].first, "UITabSet") == 0)
            {
                found = true;
                UIBaseObject *o = UILoaderSetup::registeredExtensions()[i].second->Create();
                CHECK_STR(o->GetTypeName(), "UITabSet");
                o->Detach(0);
            }
        CHECK(found);
    }

    // the context stack: sound requests without a handler are reported, with one they reach it
    {
        static std::string last;
        UIMenuContext::SetSoundHandler([](const char *s) { last = s; });
        UIMenuContext::PlaySound("snd_open");
        CHECK_STR(last.c_str(), "snd_open");
        UIMenuContext::SetSoundHandler(nullptr);
    }

    // live2 fixes 3: UIManager::ProcessMessage routes the input through the open popup / radial menu and closes it (user report: "after choosing
    // a radial option the menu stays open")
    {
        UIPage *const root = new UIPage;
        root->Attach(0);
        root->SetName("root");
        root->SetSize(UISize(800, 600));
        root->SetVisible(true);
        root->SetEnabled(true);
        UIManager::gUIManager().SetRootPage(root);

        UIPage *const menu = new UIPage;
        menu->Attach(0);   // the test keeps it across the pushes (PopContextWidgets releases the stack's hold)
        menu->SetName("menu");
        menu->SetSize(UISize(100, 100));
        menu->SetLocation(UIPoint(100, 100), false);
        UIButton *const item = new UIButton;
        item->SetName("item");
        item->SetSize(UISize(100, 20));
        item->SetLocation(UIPoint(0, 0), false);
        item->SetIsPopupButton(true);   // the radial / popup menu buttons (UIButton::HandleButtonRelease answers false after the press)
        item->SetVisible(true);
        item->SetEnabled(true);
        menu->AddChild(item);

        const auto send = [](UIMessage::MessageType type, int x, int y, unsigned short key)
        {
            UIMessage m;
            m.Type = type;
            m.MouseCoords = UIPoint(x, y);
            m.Keystroke = key;
            return UIManager::gUIManager().ProcessMessage(m);
        };

        // a click outside the menu closes it and is eaten
        UIMenuContext::PushContextWidget(menu, 0, false);
        CHECK(UIMenuContext::GetContextPage() != nullptr);
        CHECK(send(UIMessage::LeftMouseDown, 500, 500, 0));
        CHECK(UIMenuContext::GetContextPage() == nullptr);
        send(UIMessage::LeftMouseUp, 500, 500, 0);

        // the press over an item keeps it open, the release presses the item and closes the menu
        UIMenuContext::PushContextWidget(menu, 0, false);
        send(UIMessage::MouseMove, 110, 105, 0);
        send(UIMessage::LeftMouseDown, 110, 105, 0);
        CHECK(UIMenuContext::GetContextPage() != nullptr);
        send(UIMessage::LeftMouseUp, 110, 105, 0);
        CHECK(UIMenuContext::GetContextPage() == nullptr);
        CHECK(UIManager::gUIManager().GetContextPopWasMouseUp());

        // Escape closes it
        UIMenuContext::PushContextWidget(menu, 0, false);
        CHECK(send(UIMessage::KeyDown, 0, 0, UIMessage::Escape));
        CHECK(UIMenuContext::GetContextPage() == nullptr);

        // without a menu the click reaches the root page as before
        send(UIMessage::LeftMouseDown, 500, 500, 0);
        send(UIMessage::LeftMouseUp, 500, 500, 0);
        CHECK(UIMenuContext::GetContextPage() == nullptr);

        UIManager::gUIManager().SetRootPage(nullptr);
        menu->Detach(0);
        root->Detach(0);
    }

    // live2 fixes 3: the tooltip (user report: "no hover text anywhere") - the walk from the widget under the pointer to the text and the style, and the
    // delay of UIManager::Update / ProcessMessage
    {
        UIMenuSetup::install();   // the tooltip hooks
        UIPage *const root = new UIPage;
        root->Attach(0);
        root->SetName("root");
        root->SetSize(UISize(800, 600));
        root->SetVisible(true);
        root->SetEnabled(true);
        UITooltipStyle *const tts = new UITooltipStyle;
        tts->SetName("tts");
        root->AddChild(tts);
        UIPage *const panel = new UIPage;
        panel->SetName("panel");
        panel->SetSize(UISize(200, 200));
        panel->SetLocation(UIPoint(10, 10), false);
        panel->SetVisible(true);
        panel->SetEnabled(true);
        root->AddChild(panel);
        UIButton *const button = new UIButton;
        button->SetName("button");
        button->SetSize(UISize(50, 20));
        button->SetLocation(UIPoint(5, 5), false);
        button->SetVisible(true);
        button->SetEnabled(true);
        button->SetLocalTooltip(UIUnicode::narrowToWide("Hello"));
        panel->AddChild(button);
        UIManager &manager = UIManager::gUIManager();
        manager.SetRootPage(root);
        CHECK(panel->SetProperty(UILowerString("TooltipStyle"), UIUnicode::narrowToWide("/tts")));

        UIString text;
        const UIBaseObject *style = nullptr;
        CHECK(manager.GetTooltipAt(UIPoint(20, 20), text, style));          // the button's text, the style of its parent
        CHECK(text == UIUnicode::narrowToWide("Hello"));
        CHECK(style == tts);
        CHECK(!manager.GetTooltipAt(UIPoint(500, 500), text, style));       // nothing under the pointer gives a tooltip

        static unsigned long now = 1000;
        UIManager::SetTimeSource([]() { return now; });
        manager.SetTooltipDelay(0.5f);                                       // 30 ticks
        CHECK_EQ(manager.GetTooltipDelay(), 30);
        manager.ResetTime();
        UIMessage move;
        move.Type = UIMessage::MouseMove;
        move.MouseCoords = UIPoint(20, 20);
        manager.ProcessMessage(move);
        now += 100;                                                          // 6 ticks: the button becomes the widget under the pointer, the delay starts
        manager.Update();
        CHECK(!manager.IsTooltipShowing());
        CHECK_EQ(manager.GetTooltipCountdown(), 30);
        now += 300;                                                          // 18 ticks of 30
        manager.Update();
        CHECK(!manager.IsTooltipShowing());
        now += 300;
        manager.Update();
        CHECK(manager.IsTooltipShowing());
        move.MouseCoords = UIPoint(22, 21);                                  // a small move keeps the shown tooltip
        manager.ProcessMessage(move);
        CHECK(manager.IsTooltipShowing());
        move.MouseCoords = UIPoint(40, 21);                                  // farther than twice the drag threshold: the delay starts again
        manager.ProcessMessage(move);
        CHECK(!manager.IsTooltipShowing());

        UIManager::SetTimeSource([]() { return 0ul; });
        manager.SetRootPage(nullptr);
        root->Detach(0);
    }

    std::printf("checks %d failures %d\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
