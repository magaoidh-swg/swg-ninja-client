// UIPage.cpp -- see UIPage.h for the layout and the UNIMPLEMENTED list.
#include "UIPage.h"

#include "UIButton.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIUtils.h"

#include <algorithm>
#include <cstring>

const char *const UIPage::TypeName = "Page";                                            // string
const UILowerString UIPage::PropertyName::DoNotPackChildren("DoNotPackChildren");
const UILowerString UIPage::MethodName::Pack("Pack");

UIPage::UIPage()
    : mObjects(new UIObjectList), mTabOrder(new UIObjectList), mScratchVector(nullptr), mWidgetWithKeyboardFocus(nullptr),
      mWidgetWithMouseLock(nullptr), mWidgetUnderMouse(nullptr), mWidgets(new UIWidgetList), mPageAttributeFlags(PA_Initialize),
      mCodeData(nullptr)
{
    UIWidget::SetSelectable(false);
}

UIPage::~UIPage()
{
    while (!mObjects->empty())
    {
        UIBaseObject *child = mObjects->front();
        child->SetParent(nullptr);
        child->Detach(this);
        mObjects->pop_front();
    }
    if (mWidgetWithKeyboardFocus)
        UIPage::SelectChild(nullptr);
    if (mWidgetWithMouseLock)
    {
        mWidgetWithMouseLock->Detach(this);
        mWidgetWithMouseLock = nullptr;
    }
    if (mWidgetUnderMouse)
    {
        mWidgetUnderMouse->Detach(this);
        mWidgetUnderMouse = nullptr;
    }
    mTabOrder->clear();
    delete mObjects;
    mObjects = nullptr;
    delete mTabOrder;
    mTabOrder = nullptr;
    delete mWidgets;
    mWidgets = nullptr;
    delete mScratchVector;
    mScratchVector = nullptr;
    mCodeData = nullptr;
    mWidgetWithKeyboardFocus = nullptr;
}

bool UIPage::IsA(const UITypeID type) const { return type == TUIPage || UIWidget::IsA(type); }
const char *UIPage::GetTypeName() const { return TypeName; }
UIBaseObject *UIPage::Clone() const { return new UIPage; }

bool UIPage::SetPageAttribute(PageAttributeFlags flag, bool value) const
{
    if (!value)
    {
        if ((static_cast<unsigned>(flag) & static_cast<unsigned>(mPageAttributeFlags)) != 0)
        {
            mPageAttributeFlags &= ~static_cast<int>(flag);
            return true;
        }
        return false;
    }
    if ((static_cast<unsigned>(flag) & static_cast<unsigned>(mPageAttributeFlags)) == 0)
    {
        mPageAttributeFlags |= static_cast<int>(flag);
        return true;
    }
    return false;
}

// ------------------------------------------------------------------------------------------------------------- properties

bool UIPage::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == MethodName::Pack)
    {
        Pack();
        return true;
    }
    const std::string &text = name.get();
    const size_t sep = text.find('.');
    if (!text.empty() && sep != std::string::npos)
    {
        for (UIObjectList::iterator o = mObjects->begin(); o != mObjects->end(); ++o)
        {
            UIBaseObject *obj = *o;
            if (obj->IsName(text.c_str(), static_cast<unsigned long>(sep)))
                return obj->SetProperty(UILowerString(text.c_str() + sep + 1), value);
        }
    }
    if (name == PropertyName::DoNotPackChildren)
    {
        bool b = false;
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        SetDoNotPackChildren(b);
        return true;
    }
    return UIWidget::SetProperty(name, value);
}

bool UIPage::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::DoNotPackChildren)
        return UIUtils::FormatBoolean(value, GetDoNotPackChildren());
    return UIWidget::GetProperty(name, value);
}

void UIPage::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::DoNotPackChildren);
    UIWidget::GetPropertyNames(in, forCopy);
}

void UIPage::ResetLocalizedStrings()
{
    for (UIObjectList::iterator i = mObjects->begin(); i != mObjects->end(); ++i)
        (*i)->ResetLocalizedStrings();
}

// ------------------------------------------------------------------------------------------------------------------ children

// shared tail of AddChild / InsertChildBefore / InsertChildAfter
void UIPage::appendChildCommon(UIBaseObject *child)
{
    child->SetParent(this);
    child->Attach(this);
    if (child->IsA(TUIWidget))
    {
        UIWidget *w = static_cast<UIWidget *>(child);
        mTabOrder->push_back(w);
        SetPageAttribute(PA_WidgetVectorDirty, true);
        w->ResetPackLocationInfo();
        w->ResetPackSizeInfo();
        if (!mScratchVector && child->IsA(TUIButton))
            mScratchVector = new UIWidgetList;
    }
}

bool UIPage::AddChild(UIBaseObject *child)
{
    if (!child || child == this)
        return false;
    mObjects->push_back(child);
    appendChildCommon(child);
    return true;
}

bool UIPage::InsertChildBefore(UIBaseObject *child, const UIBaseObject *before)
{
    if (!child || child == this)
        return false;
    if (!before)
        mObjects->push_back(child);
    else
    {
        UIObjectList::iterator it = std::find(mObjects->begin(), mObjects->end(), const_cast<UIBaseObject *>(before));
        mObjects->insert(it, child);   // not found -> appended (iterator == end)
    }
    appendChildCommon(child);
    return true;
}

bool UIPage::InsertChildAfter(UIBaseObject *child, const UIBaseObject *after)
{
    if (!child || child == this)
        return false;
    if (!after)
        mObjects->push_front(child);
    else
    {
        UIObjectList::iterator it = std::find(mObjects->begin(), mObjects->end(), const_cast<UIBaseObject *>(after));
        if (it == mObjects->end())
        {
            // not found: the original inserts before the element following the end sentinel, i.e. at the front (or appends to an empty list)
            mObjects->push_front(child);
        }
        else
        {
            ++it;
            mObjects->insert(it, child);   // end() when `after` was the last child -> append
        }
    }
    appendChildCommon(child);
    return true;
}

void UIPage::AddOverlay(UIWidget *overlay)
{
    overlay->Attach(this);
    mObjects->push_front(overlay);
    SetPageAttribute(PA_WidgetVectorDirty, true);
}

void UIPage::RemoveOverlay(UIWidget *overlay) { RemoveChild(overlay); }

bool UIPage::RemoveChild(UIBaseObject *child)
{
    for (UIBaseObject *p = child; p != nullptr && p != this; p = p->GetParent())
    {
        if (p == mWidgetWithKeyboardFocus)
            SelectChild(nullptr);
    }
    if (mWidgetWithMouseLock && child == mWidgetWithMouseLock)
    {
        mWidgetWithMouseLock->Detach(this);
        mWidgetWithMouseLock = nullptr;
    }
    if (mWidgetUnderMouse && child == mWidgetUnderMouse)
    {
        mWidgetUnderMouse->Detach(this);
        mWidgetUnderMouse = nullptr;
    }
    for (UIObjectList::iterator i = mObjects->begin(); i != mObjects->end(); ++i)
    {
        if (*i == child)
        {
            mObjects->erase(i);
            if (child->IsA(TUIWidget))
            {
                for (UIObjectList::iterator j = mTabOrder->begin(); j != mTabOrder->end(); ++j)
                {
                    if (*j == child)
                    {
                        mTabOrder->erase(j);
                        break;
                    }
                }
                SetPageAttribute(PA_WidgetVectorDirty, true);
            }
            child->SetParent(nullptr);
            child->Detach(this);
            return true;
        }
    }
    return false;
}

void UIPage::SelectChild(UIBaseObject *child)
{
    UIWidget *w = static_cast<UIWidget *>(child);
    if (mWidgetWithKeyboardFocus == w)
        return;
    if (w)
    {
        if (!w->CanSelect())
            return;
        w->Attach(this);
    }
    if (mWidgetWithKeyboardFocus)
    {
        mWidgetWithKeyboardFocus->SetSelected(false);
        mWidgetWithKeyboardFocus->Detach(this);
        mWidgetWithKeyboardFocus = nullptr;
    }
    mWidgetWithKeyboardFocus = w;
    if (w)
        w->SetSelected(true);
}

UIWidget *UIPage::GetFocusedLeafWidget()
{
    if (mWidgetWithKeyboardFocus)
        return mWidgetWithKeyboardFocus->GetFocusedLeafWidget();
    return UIWidget::GetFocusedLeafWidget();
}

UIBaseObject *UIPage::GetChild(const char *name) const
{
    const char *sep = std::strchr(name, '.');
    size_t len = sep ? static_cast<size_t>(sep - name) : std::strlen(name);
    for (;;)
    {
        for (UIObjectList::const_iterator i = mObjects->begin(); i != mObjects->end(); ++i)
        {
            UIBaseObject *o = *i;
            if (o->IsName(name, static_cast<unsigned long>(len)))
            {
                if (sep)
                {
                    UIBaseObject *c = o->GetChild(name + len + 1);
                    if (c)
                        return c;
                }
                else
                    return o;
            }
        }
        if (!sep)
            return nullptr;
        sep = std::strchr(sep + 1, '.');
        len = sep ? static_cast<size_t>(sep - name) : std::strlen(name);
    }
}

void UIPage::GetChildren(UIObjectList &out) const { out.insert(out.end(), mObjects->begin(), mObjects->end()); }
unsigned long UIPage::GetChildCount() const { return static_cast<unsigned long>(mObjects->size()); }

void UIPage::MinimizeResources()
{
    for (UIObjectList::iterator i = mObjects->begin(); i != mObjects->end(); ++i)
        (*i)->MinimizeResources();
}

void UIPage::GetWidgetList(UIWidgetList &out) const
{
    for (UIObjectList::const_iterator i = mObjects->begin(); i != mObjects->end(); ++i)
        if ((*i)->IsA(TUIWidget))
            out.push_back(static_cast<UIWidget *>(*i));
}

bool UIPage::CanChildMove(UIBaseObject *child, ChildMovementDirection direction)
{
    if (!child)
        return false;
    for (UIObjectList::const_iterator i = mObjects->begin(); i != mObjects->end(); ++i)
    {
        if (*i == child)
        {
            if (i == mObjects->begin())
            {
                if (direction == Up || direction == Top)
                    return false;
            }
            else if (++i == mObjects->end())
            {
                if (direction == Down || direction == Bottom)
                    return false;
            }
            return true;
        }
    }
    return false;
}

void UIPage::ChangeFocusOrder(UIWidget *insertBefore, UIWidget *child)
{
    UIObjectList::iterator insertIter = insertBefore ? std::find(mTabOrder->begin(), mTabOrder->end(), static_cast<UIBaseObject *>(insertBefore))
                                                      : mTabOrder->end();
    UIObjectList::iterator childIter = std::find(mTabOrder->begin(), mTabOrder->end(), static_cast<UIBaseObject *>(child));
    if (childIter == mTabOrder->end())
        return;
    mTabOrder->erase(childIter);
    mTabOrder->insert(insertIter, child);
}

bool UIPage::MoveChild(UIBaseObject *child, ChildMovementDirection direction)
{
    if (!child)
        return false;
    SetPageAttribute(PA_WidgetVectorDirty, true);
    UIObjectList::iterator i = std::find(mObjects->begin(), mObjects->end(), child);
    if (i == mObjects->end())
        return false;
    UIBaseObject *o = *i;
    if (direction == Up)
    {
        if (i != mObjects->begin())
        {
            --i;
            UIBaseObject *insertBefore = *i;
            mObjects->insert(i, o);
            mObjects->erase(++i);
            if (child->IsA(TUIWidget) && insertBefore->IsA(TUIWidget))
                ChangeFocusOrder(static_cast<UIWidget *>(insertBefore), static_cast<UIWidget *>(child));
            return true;
        }
    }
    else if (direction == Top)
    {
        if (i != mObjects->begin())
        {
            UIBaseObject *insertBefore = mTabOrder->empty() ? nullptr : mTabOrder->front();
            mObjects->insert(mObjects->begin(), o);
            mObjects->erase(i);
            if (child->IsA(TUIWidget) && insertBefore != child && (!insertBefore || insertBefore->IsA(TUIWidget)))
                ChangeFocusOrder(static_cast<UIWidget *>(insertBefore), static_cast<UIWidget *>(child));
            return true;
        }
    }
    else if (direction == Down)
    {
        UIObjectList::iterator insertPoint = i;
        ++insertPoint;
        if (insertPoint != mObjects->end())
            ++insertPoint;
        UIBaseObject *insertBefore = insertPoint != mObjects->end() ? *insertPoint : nullptr;
        mObjects->insert(insertPoint, o);
        mObjects->erase(i);
        if (child->IsA(TUIWidget) && (!insertBefore || insertBefore->IsA(TUIWidget)))
            ChangeFocusOrder(static_cast<UIWidget *>(insertBefore), static_cast<UIWidget *>(child));
        return true;
    }
    else if (direction == Bottom)
    {
        if (o != mObjects->back())
        {
            mObjects->insert(mObjects->end(), o);
            mObjects->erase(i);
            if (child->IsA(TUIWidget))
                ChangeFocusOrder(nullptr, static_cast<UIWidget *>(child));
            return true;
        }
    }
    return false;
}

void UIPage::Link()
{
    UIWidget::Link();
    bool hasData = false;
    for (UIObjectList::iterator i = mObjects->begin(); i != mObjects->end(); ++i)
    {
        (*i)->Link();
        if (!hasData)
            hasData = (*i)->IsA(TUIData);
    }
    if (hasData)
        mCodeData = GetObjectFromPath("CodeData", TUIData);
}

void UIPage::Clear()
{
    UIObjectList copy(mObjects->begin(), mObjects->end());
    for (UIObjectList::iterator i = copy.begin(); i != copy.end(); ++i)
        RemoveChild(*i);
}

// ------------------------------------------------------------------------------------------------------------ widget cache

void UIPage::BuildWidgetVector() const
{
    mWidgets->clear();
    for (UIObjectList::const_iterator i = mObjects->begin(); i != mObjects->end(); ++i)
        if ((*i)->IsA(TUIWidget))
            mWidgets->push_back(static_cast<UIWidget *>(*i));
    SetPageAttribute(PA_WidgetVectorDirty, false);
}

UIPage::UIWidgetList &UIPage::GetWidgetVector() const
{
    if (HasPageAttribute(PA_WidgetVectorDirty))
        BuildWidgetVector();
    return *mWidgets;
}

void UIPage::CleanUpFocusHandles()
{
    if (mWidgetWithKeyboardFocus)
        SelectChild(nullptr);
    if (mWidgetWithMouseLock)
    {
        mWidgetWithMouseLock->Detach(this);
        mWidgetWithMouseLock = nullptr;
    }
    if (mWidgetUnderMouse)
    {
        mWidgetUnderMouse->Detach(this);
        mWidgetUnderMouse = nullptr;
    }
}

bool UIPage::CanSelectForTab() const
{
    if (!UIWidget::CanSelect())
        return false;
    const UIWidgetList &widgets = GetWidgetVector();
    for (size_t i = 0; i < widgets.size(); ++i)
    {
        UIWidget *w = widgets[i];
        const bool ok = w->IsA(TUIPage) ? static_cast<UIPage *>(w)->CanSelectForTab() : w->CanSelect();
        if (ok)
            return true;
    }
    return false;
}

bool UIPage::CanSelect() const
{
    if (!UIWidget::CanSelect())
        return false;
    const UIWidgetList &widgets = GetWidgetVector();
    for (size_t i = 0; i < widgets.size(); ++i)
        if (widgets[i]->CanSelect())
            return true;
    return IsSelectable();
}

void UIPage::SetSelected(const bool b)
{
    UIWidget::SetSelected(b);
    if (!b)
    {
        const UIWidgetList &widgets = GetWidgetVector();
        for (size_t i = 0; i < widgets.size(); ++i)
            widgets[i]->SetSelected(false);
        CleanUpFocusHandles();
    }
}

void UIPage::SetUnderMouse(bool b)
{
    UIWidget::SetUnderMouse(b);
    if (!b)
    {
        if (!IsEnabled() || !WillDraw() || !GetsInput())
            SetAttribute(BF_UnderMouseUpdated, true);
        for (UIObjectList::iterator i = mObjects->begin(); i != mObjects->end(); ++i)
            if ((*i)->IsA(TUIWidget))
                static_cast<UIWidget *>(*i)->SetUnderMouse(false);
    }
}

// UIManager::Notify calls it on the root page with the pointer position: a pending pack runs first, the page is under the mouse
// (the base setter), and every child widget not marked BF_UnderMouseUpdated is told whether it is: the children are hit tested in list order with
// the point in this page's scrolled coordinates; the first hit page recurses, any other hit widget is under the mouse; once a hit widget absorbs input
// (+0x7c bit 17) every later child is not under the mouse, nor is a child that is not visible, not enabled or does not get input.
void UIPage::UpdateUnderMouse(const UIPoint &point)
{
    if (HasPageAttribute(PA_PackDirty))                                            // (+0x120 >> 1) & 1
        Pack();                                                                    // vtable +0xec
    UIWidget::SetUnderMouse(true);
    bool absorbed = false;
    for (UIObjectList::const_iterator i = mObjects->begin(); i != mObjects->end(); ++i)
    {
        if (!(*i)->IsA(TUIWidget))
            continue;
        UIWidget *const child = static_cast<UIWidget *>(*i);
        if (child->HasAttribute(BF_UnderMouseUpdated))                             // +0x7c & 0x40000
            continue;
        if (!absorbed && child->WillDraw() && child->IsEnabled() && child->GetsInput())   // & 3, & 4, & 0x100
        {
            const UIPoint local(GetScrollLocation().x + point.x - child->GetLocation().x, GetScrollLocation().y + point.y - child->GetLocation().y);
            if (child->HitTest(local))
            {
                absorbed = child->HasAttribute(BF_AbsorbsInput);                  // (+0x7c >> 17) & 1
                if (child->IsA(TUIPage))
                    static_cast<UIPage *>(child)->UpdateUnderMouse(local);
                else
                    child->SetUnderMouse(true);                                    // vtable +0xb8
            }
            else
                child->SetUnderMouse(false);
        }
        else
            child->SetUnderMouse(false);
    }
}

void UIPage::SetScrollExtent(const UISize &s)
{
    UISize before(0, 0), after(0, 0);
    GetScrollExtent(before);
    UIWidget::SetScrollExtent(s);
    GetScrollExtent(after);
    if (before != after)
        SetPackDirty(true);
}

void UIPage::OnSizeChanged(const UISize &, const UISize &) { SetPageAttribute(PA_PackDirty, true); }

// ---------------------------------------------------------------------------------------------------------------- packing

void UIPage::Pack()
{
    if (!HasPageAttribute(PA_DoNotPackChildren))
    {
        for (UIObjectList::iterator i = mObjects->begin(); i != mObjects->end(); ++i)
        {
            UIBaseObject *o = *i;
            if (o && o->IsA(TUIWidget))
            {
                UIWidget *w = static_cast<UIWidget *>(o);
                w->PackSelfSize();       // PackSelfSize then PackSelfLocation
                w->PackSelfLocation();
            }
        }
    }
    SetPageAttribute(PA_PackDirty, false);
}

void UIPage::PackIfDirty()
{
    if (HasPageAttribute(PA_PackDirty))
        Pack();
}

void UIPage::ForcePackChildren()
{
    Pack();
    for (UIObjectList::iterator i = mObjects->begin(); i != mObjects->end(); ++i)
        if ((*i)->IsA(TUIPage))
            static_cast<UIPage *>(*i)->ForcePackChildren();
}

// ----------------------------------------------------------------------------------------------------------------- hit test

UIWidget *UIPage::GetWidgetFromPoint(const UIPoint &pt, bool mustGetInput) const
{
    if (HasPageAttribute(PA_PackDirty))
        const_cast<UIPage *>(this)->Pack();
    const UIPoint &scroll = GetScrollLocation();
    for (UIObjectList::const_iterator i = mObjects->begin(); i != mObjects->end(); ++i)
    {
        UIBaseObject *o = *i;
        if (!o->IsA(TUIWidget))
            continue;
        UIWidget *w = static_cast<UIWidget *>(o);
        const UIPoint p((pt.x - w->GetLocation().x) + scroll.x, (pt.y - w->GetLocation().y) + scroll.y);
        if (w->WillDraw() && w->HitTest(p))
        {
            if (!mustGetInput || (w->GetsInput() && w->IsEnabled()))
            {
                UIWidget *leaf = w->GetWidgetFromPoint(p, mustGetInput);
                if (leaf && leaf->IsAbsorbsInput())
                    return leaf;
                if (w->IsAbsorbsInput())
                    return w;
            }
        }
    }
    return UIWidget::GetWidgetFromPoint(pt, mustGetInput);
}


// the page that routes mouse messages to one widget regardless of the cursor position (reference counted like the original)
void UIPage::SetWidgetWithMouseLock(UIWidget *widget)
{
    AttachMember(mWidgetWithMouseLock, widget);
}

// input

// every page below this one lets go of a mouse lock (the widget gets a MouseExit when the point is not over it)
void UIPage::ReleaseMouseLock(const UIPoint &point)
{
    if (mWidgetWithMouseLock)
    {
        if (GetWidgetFromPoint(point, false) != mWidgetWithMouseLock)
        {
            UIMessage exitMessage;
            exitMessage.Type = UIMessage::MouseExit;
            mWidgetWithMouseLock->ProcessMessage(exitMessage);
        }
        mWidgetWithMouseLock->Detach(this);
        mWidgetWithMouseLock = nullptr;
    }
    for (UIObjectList::iterator i = mObjects->begin(); i != mObjects->end(); ++i)
    {
        UIBaseObject *const o = *i;
        if (o && o->IsA(TUIPage))
        {
            UIPage *const page = static_cast<UIPage *>(o);
            page->ReleaseMouseLock(UIPoint(point.x - page->GetLocation().x, point.y - page->GetLocation().y));
        }
    }
}

// the widget after `current` in the tab order that can take the focus (all of them from the start when `current` is null or hidden)
UIWidget *UIPage::GetNextTabbable(UIWidget *current)
{
    UIObjectList::iterator it = mTabOrder->begin();
    if (current && (!current->IsA(TUIWidget) || (current->HasAttribute(BF_Visible) || current->HasAttribute(BF_ForceVisible))))
    {
        for (;; ++it)
        {
            if (it == mTabOrder->end())
                return nullptr;
            if (*it == current)
            {
                ++it;
                break;
            }
        }
    }
    for (; it != mTabOrder->end(); ++it)
    {
        UIBaseObject *const o = *it;
        if (!o->IsA(TUIWidget))
            continue;
        UIWidget *const w = static_cast<UIWidget *>(o);
        const bool can = w->IsA(TUIPage) ? static_cast<UIPage *>(w)->CanSelectForTab() : w->CanSelect();       // vtable +0xa4
        if (can)
            return w;
    }
    return nullptr;
}

// the same walking backwards
UIWidget *UIPage::GetPreviousTabbable(UIWidget *current)
{
    UIObjectList::iterator end = mTabOrder->end();                                                 // the position the backward walk starts before
    if (current && (!current->IsA(TUIWidget) || (current->HasAttribute(BF_Visible) || current->HasAttribute(BF_ForceVisible))))
    {
        UIObjectList::iterator it = mTabOrder->begin();
        for (;; ++it)
        {
            if (it == mTabOrder->end())
                return nullptr;
            if (*it == current)
                break;
        }
        end = it;
    }
    while (end != mTabOrder->begin())
    {
        --end;
        UIBaseObject *const o = *end;
        if (!o->IsA(TUIWidget))
            continue;
        UIWidget *const w = static_cast<UIWidget *>(o);
        const bool can = w->IsA(TUIPage) ? static_cast<UIPage *>(w)->CanSelectForTab() : w->CanSelect();
        if (can)
            return w;
    }
    return nullptr;
}

void UIPage::MoveKeyboardFocus(bool forward)
{
    SelectChild(forward ? GetNextTabbable(mWidgetWithKeyboardFocus) : GetPreviousTabbable(mWidgetWithKeyboardFocus));      // vtable +0x48
}

// Tab / Shift+Tab; walks into sub pages, up to the parent when this page has nothing to select and wraps at the root
void UIPage::ProcessTab(const UIMessage &msg, bool allowParent)
{
    UIPage *page = this;
    for (;;)
    {
        const bool backwards = msg.Modifiers.LeftShift || msg.Modifiers.RightShift;
        for (;;)
        {
            for (;;)
            {
                UIWidget *const before = page->mWidgetWithKeyboardFocus;
                page->MoveKeyboardFocus(!backwards);
                UIWidget *const after = page->mWidgetWithKeyboardFocus;
                if (!after)
                    break;
                if (before == after || !after->IsA(TUIPage))
                    return;
                page = static_cast<UIPage *>(after);
                page->CleanUpFocusHandles();
                allowParent = false;
            }
            UIBaseObject *const parent = page->GetParent();
            UIPage *const parentPage = parent && parent->IsA(TUIPage) ? static_cast<UIPage *>(parent) : nullptr;
            if (!parent || !parentPage || page->IsTabRoot() || !parent->GetParent())
                break;
            if (!allowParent)
                return;
            allowParent = true;
            page = parentPage;
        }
        page->MoveKeyboardFocus(!backwards);
        if (!page->mWidgetWithKeyboardFocus || !page->mWidgetWithKeyboardFocus->IsA(TUIPage))
            return;
        page = static_cast<UIPage *>(page->mWidgetWithKeyboardFocus);
        allowParent = false;
    }
}

UIButton *UIPage::FindButton(bool defaultButton, bool recurse)
{
    if (recurse && mWidgetWithKeyboardFocus && mWidgetWithKeyboardFocus->IsA(TUIPage))
        if (UIButton *const found = static_cast<UIPage *>(mWidgetWithKeyboardFocus)->FindButton(defaultButton, recurse))
            return found;
    for (UIObjectList::iterator i = mObjects->begin(); i != mObjects->end(); ++i)
    {
        UIBaseObject *const o = *i;
        if (!o->IsA(TUIButton))
            continue;
        UIButton *const button = static_cast<UIButton *>(o);
        if ((defaultButton ? button->IsDefaultButton() : button->IsCancelButton()) && button->HasAttribute(BF_Visible) && button->HasAttribute(BF_GetsInput) &&
            button->HasAttribute(BF_Enabled))
            return button;
    }
    for (UIObjectList::iterator i = mObjects->begin(); i != mObjects->end(); ++i)
    {
        UIBaseObject *const o = *i;
        if (!o->IsA(TUIPage))
            continue;
        UIPage *const page = static_cast<UIPage *>(o);
        if (page->HasAttribute(BF_Visible) && page->HasAttribute(BF_GetsInput) && page->HasAttribute(BF_Enabled))
            if (UIButton *const found = page->FindButton(defaultButton, recurse))
                return found;
    }
    return nullptr;
}

bool UIPage::ProcessMessage(const UIMessage &msg)
{
    if (UIWidget::ProcessMessage(msg))
        return true;
    const int type = static_cast<int>(msg.Type);
    if (type >= UIMessage::DragFirst && type <= UIMessage::DragLast)
        return false;                                                                              // drag messages go straight to the widgets involved
    if (type == UIMessage::ContextRequest)
    {
        // "testpopupds": a debugging popup built from a data source container named so (UIPopupMenu: a later package)
        if (UIBaseObject *const dso = GetChild("testpopupds"))
            if (dso->IsA(TUIDataSourceContainer))
                UIManager::reportUnimplemented("UIPage::ProcessMessage: the testpopupds debug popup menu (ContextRequest)");
        return false;
    }
    if (msg.IsIMEMessage() && mWidgetWithKeyboardFocus)
        if (mWidgetWithKeyboardFocus->WantsMessage(msg) && mWidgetWithKeyboardFocus->ProcessMessage(msg))
            return true;

    if (type >= UIMessage::KeyFirst && type <= UIMessage::KeyLast)
    {
        const bool noFocus = mWidgetWithKeyboardFocus == nullptr;
        if (noFocus || !mWidgetWithKeyboardFocus->WantsMessage(msg))
            if (msg.Keystroke != UIMessage::Escape || !noFocus)
                MoveKeyboardFocus(true);
        if (msg.Keystroke == UIMessage::Tab)
        {
            if (type == UIMessage::KeyUp)
                return true;
            if (!mWidgetWithKeyboardFocus)
            {
                MoveKeyboardFocus(!(msg.Modifiers.LeftShift || msg.Modifiers.RightShift));
                if (mWidgetWithKeyboardFocus)
                {
                    if (mWidgetWithKeyboardFocus->IsA(TUIPage))
                        return mWidgetWithKeyboardFocus->ProcessMessage(msg);
                    mWidgetWithKeyboardFocus->SetSelected(true);
                    return true;
                }
            }
            else if (mWidgetWithKeyboardFocus->IsA(TUIPage) || mWidgetWithKeyboardFocus->HasAttribute(BF_AbsorbsTab))
                return mWidgetWithKeyboardFocus->ProcessMessage(msg);
            ProcessTab(msg, true);
            return true;
        }

        if (!mWidgetWithKeyboardFocus || !mWidgetWithKeyboardFocus->WillDraw() || !mWidgetWithKeyboardFocus->GetsInput() ||
            !mWidgetWithKeyboardFocus->IsEnabled())
            if (msg.Keystroke != UIMessage::Escape || mWidgetWithKeyboardFocus)
                MoveKeyboardFocus(true);
        if (mWidgetWithKeyboardFocus && mWidgetWithKeyboardFocus->WantsMessage(msg))
            if (mWidgetWithKeyboardFocus->ProcessMessage(msg))
                return true;
        if (type != UIMessage::KeyUp)
        {
            if (msg.Keystroke == UIMessage::Enter)
            {
                if (UIButton *const button = FindButton(true, true))
                {
                    button->Press();
                    return true;
                }
            }
            else if (msg.Keystroke == UIMessage::Escape)
            {
                const UIMessageModifierData &m = msg.Modifiers;
                if (!m.LeftShift && !m.RightShift && !m.LeftControl && !m.RightControl && !m.LeftAlt && !m.RightAlt)
                    if (UIButton *const button = FindButton(false, true))
                    {
                        button->Press();
                        return true;
                    }
            }
        }
        return false;
    }

    if (type < UIMessage::MouseFirst || type > UIMessage::MouseLast)
        return IsAbsorbsInput();                                                                   // IME and other messages are only absorbed

    if (mWidgetWithMouseLock)
    {
        // the widget with the lock may not be a direct child of this page: the offset is the sum of the locations up to this page
        long x = mWidgetWithMouseLock->GetLocation().x, y = mWidgetWithMouseLock->GetLocation().y;
        for (UIBaseObject *parent = mWidgetWithMouseLock->GetParent(); parent && parent != this; parent = parent->GetParent())
            if (parent->IsA(TUIWidget))
            {
                x += static_cast<UIWidget *>(parent)->GetLocation().x;
                y += static_cast<UIWidget *>(parent)->GetLocation().y;
            }
        UIMessage translated = msg;
        translated.MouseCoords = UIPoint(GetScrollLocation().x + (msg.MouseCoords.x - x), GetScrollLocation().y + (msg.MouseCoords.y - y));
        const bool processed = mWidgetWithMouseLock->ProcessMessage(translated);
        if (mWidgetWithMouseLock && (type == UIMessage::LeftMouseUp || type == UIMessage::MiddleMouseUp || type == UIMessage::RightMouseUp || type == UIMessage::MouseExit))
        {
            if (!mWidgetWithMouseLock->HitTest(translated.MouseCoords))
            {
                UIMessage exitMessage = translated;
                exitMessage.Type = UIMessage::MouseExit;
                if (mWidgetUnderMouse)
                {
                    mWidgetUnderMouse->ProcessMessage(exitMessage);
                    mWidgetUnderMouse->Detach(this);
                    mWidgetUnderMouse = nullptr;
                }
            }
            mWidgetWithMouseLock->Detach(this);
            mWidgetWithMouseLock = nullptr;
        }
        return processed;
    }

    bool childWasHit = false;
    if (ProcessMouseMessageUsingControlSet(msg, *mObjects, childWasHit))
        return true;
    if (ProcessUserMessage(msg))
        return true;
    if (type >= UIMessage::MouseFirst && type <= UIMessage::MouseLastButton && !HasAttribute(BF_UserModifying) &&
        (HasAttribute(BF_UserMovable) || HasAttribute(BF_UserResizable) || HasAttribute(BF_UserDragScrollable)))
        return IsAbsorbsInput();
    return false;
}

// offers a mouse message to the widgets of `controls` in order (hit test, enter / exit, lock on press, focus on press)
bool UIPage::ProcessMouseMessageUsingControlSet(const UIMessage &msg, const UIObjectList &controls, bool &childWasHit)
{
    const UIPoint scroll = GetScrollLocation();
    UIManager &manager = UIManager::gUIManager();
    for (UIObjectList::const_iterator i = controls.begin(); i != controls.end(); ++i)
    {
        UIBaseObject *const o = *i;
        if (!o || !o->IsA(TUIWidget))
            continue;
        UIWidget *const w = static_cast<UIWidget *>(o);
        if (!w->IsEnabled())
            continue;
        const UIPoint p(scroll.x + (msg.MouseCoords.x - w->GetLocation().x), scroll.y + (msg.MouseCoords.y - w->GetLocation().y));
        if (!w->WantsMessage(msg))
            continue;
        if (!((msg.Type == UIMessage::MouseExit && w == mWidgetUnderMouse) || (w->WillDraw() && w->HitTest(p))))
            continue;

        childWasHit = true;
        UIMessage translated = msg;
        translated.MouseCoords = p;
        w->Attach(nullptr);
        bool processed = w->ProcessMessage(translated);
        w->Detach(nullptr);

        if (msg.Type == UIMessage::LeftMouseDown || msg.Type == UIMessage::MiddleMouseDown || msg.Type == UIMessage::RightMouseDown)
            if (processed && w != mWidgetWithMouseLock)
                SetWidgetWithMouseLock(w);
        if (!processed && w->IsAbsorbsInput())
        {
            if (manager.IsContextMessage(msg, true) && w->IsContextCapable(true))
                processed = true;
            if (manager.IsContextMessage(msg, false) && w->IsContextCapable(false))
                processed = true;
        }
        if (processed || w->IsAbsorbsInput())
        {
            if (msg.Type == UIMessage::MouseMove && mWidgetUnderMouse != w)
            {
                if (mWidgetUnderMouse)
                {
                    UIMessage leave = translated;
                    leave.Type = UIMessage::MouseExit;
                    leave.MouseCoords = UIPoint(0, 0);
                    mWidgetUnderMouse->ProcessMessage(leave);
                    if (mWidgetUnderMouse)
                    {
                        mWidgetUnderMouse->Detach(this);
                        mWidgetUnderMouse = nullptr;
                    }
                }
                mWidgetUnderMouse = w;
                UIMessage enter = translated;
                enter.Type = UIMessage::MouseEnter;
                enter.MouseCoords = p;
                mWidgetUnderMouse->ProcessMessage(enter);
                mWidgetUnderMouse->Attach(this);
            }
            if (msg.MovesFocus() && w != mWidgetWithKeyboardFocus)
            {
                const bool can = w->IsA(TUIPage) ? static_cast<UIPage *>(w)->CanSelectForTab() : w->CanSelect();
                if (can)
                    SelectChild(w);
            }
            return processed;
        }
    }
    if (!childWasHit && msg.Type == UIMessage::MouseMove && mWidgetUnderMouse)
    {
        UIMessage leave = msg;
        leave.MouseCoords = UIPoint(scroll.x + (msg.MouseCoords.x - mWidgetUnderMouse->GetLocation().x), scroll.y + (msg.MouseCoords.y - mWidgetUnderMouse->GetLocation().y));
        leave.Type = UIMessage::MouseExit;
        mWidgetUnderMouse->ProcessMessage(leave);
        mWidgetUnderMouse->Detach(this);
        mWidgetUnderMouse = nullptr;
    }
    return false;
}

