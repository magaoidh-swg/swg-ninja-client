// UIMenuContext.cpp -- see UIMenuContext.h.
#include "UIMenuContext.h"

#include "UIManager.h"
#include "UIPage.h"
#include "UIWidget.h"

#include <vector>

namespace
{
    UIPage *s_contextPage = nullptr;         // UIManager +0xd8
    bool s_keystrokePopsContext = false;     // UIManager +0xe9
    bool s_popping = false;                  // the guard byte
    UIMenuContext::SoundHandler s_soundHandler = nullptr;

    // place `widget` relative to its current location according to `placement`, then (clipToParent) pull it back inside its parent
    void placeWidget(UIWidget &widget, int placement, bool clipToParent)
    {
        const UISize size = widget.GetSize();
        int dx = 0, dy = 0;
        switch (placement)
        {
        case 1:
            dx = -(size.x / 2);
            break;
        case 2:
            dx = -size.x;
            break;
        case 3:
            dx = -size.x;
            dy = -(size.y / 2);
            break;
        case 4:
            dx = -size.x;
            dy = -size.y;
            break;
        case 5:
            dx = -(size.x / 2);
            dy = -size.y;
            break;
        case 6:
            dy = -size.y;
            break;
        case 7:
            dy = -(size.y / 2);
            break;
        case 8:
            dx = -(size.x / 2);
            dy = -(size.y / 2);
            break;
        default:
            break;
        }
        widget.SetLocation(UIPoint(widget.GetLocation().x + dx, widget.GetLocation().y + dy), false);
        if (!clipToParent)
            return;
        const UIWidget *parent = widget.GetParentWidget();
        if (!parent)
            return;
        int left = widget.GetLocation().x;
        int top = widget.GetLocation().y;
        const int right = left + widget.GetSize().x;
        const int bottom = top + widget.GetSize().y;
        if (bottom >= parent->GetSize().y)
            top += parent->GetSize().y - bottom;
        if (right >= parent->GetSize().x)
            left += parent->GetSize().x - right;
        if (top < 1)
            top = 0;
        if (left < 1)
            left = 0;
        widget.SetLocation(UIPoint(left, top), false);
    }
}

namespace
{
    // live2 fixes 3: UIManager::ProcessMessage reads the stack through these (the ui library cannot call this one directly)
    void registerWithManager()
    {
        static bool s_registered = false;
        if (s_registered)
            return;
        s_registered = true;
        UIManager::ContextStack stack;
        stack.getContextPage = &UIMenuContext::GetContextPage;
        stack.popContextWidgets = &UIMenuContext::PopContextWidgets;
        stack.getKeystrokePopsContext = &UIMenuContext::GetKeystrokePopsContext;
        stack.setKeystrokePopsContext = &UIMenuContext::SetKeystrokePopsContext;
        stack.updatePendingPops = &UIMenuContext::UpdatePendingPops;                 // run by UIManager::Notify
        UIManager::SetContextStack(stack);
    }
}

void UIMenuContext::SetKeystrokePopsContext(bool b) { s_keystrokePopsContext = b; }
bool UIMenuContext::GetKeystrokePopsContext() { return s_keystrokePopsContext; }
UIPage *UIMenuContext::GetContextPage() { return s_contextPage; }

void UIMenuContext::SetSoundHandler(SoundHandler handler) { s_soundHandler = handler; }

void UIMenuContext::PlaySound(const char *soundName)
{
    if (s_soundHandler)
        s_soundHandler(soundName);
    else
        UIManager::gUIManager().PlaySound(soundName);                               // the UI sound canvas, nothing without one
}

void UIMenuContext::PopContextWidgets(UIWidget *upTo)
{
    if (s_popping)
        return;
    s_popping = true;
    if (!s_contextPage)
    {
        s_popping = false;
        return;
    }
    UIBaseObject::UIObjectList children;
    s_contextPage->GetChildren(children);
    bool found = upTo == nullptr;
    // oldest first (the newest widget is the first child)
    for (UIBaseObject::UIObjectList::reverse_iterator it = children.rbegin(); it != children.rend(); ++it)
    {
        UIBaseObject *const object = *it;
        if (!object->IsA(TUIWidget))
            continue;
        UIWidget *const widget = static_cast<UIWidget *>(object);
        if (widget == upTo)
            found = true;
        else if (!found)
            continue;
        widget->SetVisible(false);
        widget->SetEnabled(false);
        s_contextPage->RemoveChild(widget);
        widget->Detach(nullptr);
    }
    UIBaseObject *const parent = s_contextPage->GetParent();
    if (parent && s_contextPage->GetChildrenRef().empty())
    {
        parent->RemoveChild(s_contextPage);
        s_contextPage->Detach(nullptr);
        s_contextPage = nullptr;
    }
    s_popping = false;
}

void UIMenuContext::PushContextWidget(UIWidget *widget, int placement, bool clipToParent)
{
    registerWithManager();
    widget->Attach(nullptr);
    PopContextWidgets(widget);

    if (!s_contextPage)
    {
        s_contextPage = new UIPage;
        s_contextPage->SetAbsorbsInput(false);
        s_contextPage->Attach(nullptr);
        s_contextPage->SetName("InvisibleContextPage");
    }
    UIPage *const root = UIManager::gUIManager().GetRootPage();
    if (!s_contextPage->GetParent() && root)
    {
        s_contextPage->SetSize(root->GetSize());
        s_contextPage->SetTransient(true);
        root->ReleaseMouseLock(UIPoint(0, 0));   // a widget that holds the mouse lock lets go of it before the context page is attached
        root->AddChild(s_contextPage);
        root->MoveChild(s_contextPage, UIBaseObject::Top);
    }
    if (s_contextPage->AddChild(widget))
    {
        s_contextPage->MoveChild(widget, UIBaseObject::Top);
        widget->SetVisible(true);
        widget->SetEnabled(true);
        widget->Link();
        widget->SetFocus();
        placeWidget(*widget, placement, clipToParent);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// the pending pop list
namespace
{
    std::vector<UIWidget *> &pendingPops()
    {
        static std::vector<UIWidget *> pending;
        return pending;
    }
}

void UIMenuContext::PopContextWidgetsNextFrame(UIWidget *widget)
{
    registerWithManager();                                                          // the manager's per-frame Notify pops the queued widgets
    if (widget)
        widget->Attach(nullptr);
    pendingPops().push_back(widget);
}

void UIMenuContext::UpdatePendingPops()
{
    std::vector<UIWidget *> &pending = pendingPops();
    for (size_t i = 0; i < pending.size(); ++i)
    {
        UIWidget *const widget = pending[i];
        if (widget == nullptr)
            PopContextWidgets(nullptr);
        else
        {
            if (widget->GetRefCount() > 1)
                PopContextWidgets(widget);
            widget->Detach(nullptr);
        }
    }
    pending.clear();
}

int UIMenuContext::GetPendingPopCount() { return static_cast<int>(pendingPops().size()); }
