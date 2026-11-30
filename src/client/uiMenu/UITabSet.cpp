// UITabSet.cpp -- see UITabSet.h.
#include "UITabSet.h"

#include "UICanvas.h"
#include "UIImageStyle.h"
#include "UIPage.h"
#include "UITabSetStyle.h"

#include <cstring>

const char *const UITabSet::TypeName = "UITabSet";   // string

static_assert(TUITabSet == 0x21 && TUITabSetStyle == 0x39 && TUITemplate == 9 && TUIWidget == 0x0b, "ids hard-coded in UITabSet");

const UILowerString UITabSet::PropertyName::Style("Style");
const UILowerString UITabSet::PropertyName::Template("Template");

UITabSet::UITabSet() : UIWidget(), mStyle(nullptr), mTemplate(nullptr), mActivePage(nullptr) {}

UITabSet::~UITabSet()
{
    SetStyle(nullptr);
    SetTemplate(nullptr);
}

bool UITabSet::IsA(const UITypeID type) const { return type == TUITabSet || UIWidget::IsA(type); }
const char *UITabSet::GetTypeName() const { return TypeName; }
UIBaseObject *UITabSet::Clone() const { return new UITabSet; }

void UITabSet::GetLinkPropertyNames(UIPropertyNameVector &out) const { UIWidget::GetLinkPropertyNames(out); }

void UITabSet::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(UITabSet::PropertyName::Style);
    out.push_back(UITabSet::PropertyName::Template);
    UIWidget::GetPropertyNames(out, forCopy);
}

bool UITabSet::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == UITabSet::PropertyName::Style)
    {
        UITabSetStyle *const style = static_cast<UITabSetStyle *>(GetObjectFromPath(value, TUITabSetStyle));
        if (style || value.empty())
        {
            SetStyle(style);
            return UIWidget::SetProperty(name, value);
        }
    }
    else if (name == UITabSet::PropertyName::Template)
    {
        UIBaseObject *const tmpl = GetObjectFromPath(value, TUITemplate);
        if (tmpl || value.empty())
            SetTemplate(tmpl);
    }
    return UIWidget::SetProperty(name, value);
}

bool UITabSet::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == UITabSet::PropertyName::Style)
    {
        if (mStyle)
        {
            GetPathTo(value, mStyle);
            return true;
        }
    }
    else if (name == UITabSet::PropertyName::Template)
    {
        if (mTemplate)
        {
            GetPathTo(value, mTemplate);
            return true;
        }
    }
    return UIWidget::GetProperty(name, value);
}

bool UITabSet::ProcessMessage(const UIMessage &) { return true; }

// the body pieces of the style are not drawn (the original only looks the tab cap up), only the active page is
void UITabSet::Render(UICanvas &canvas) const
{
    if (!mStyle)
        return;
    if (!mActivePage)
        return;
    UIPage::UIWidgetList widgets;
    widgets.push_back(mActivePage);
    UIPage::RenderObjects(canvas, widgets);   // PushState / PopState around it are part of the loop
}

bool UITabSet::AddChild(UIBaseObject *child)
{
    if (!child->IsA(TUIPage))
        return false;
    mPages.push_back(static_cast<UIPage *>(child));
    return true;
}

UIBaseObject *UITabSet::GetChild(const char *childName) const
{
    const char *separator = std::strchr(childName, '.');
    size_t length = separator ? static_cast<size_t>(separator - childName) : std::strlen(childName);
    for (;;)
    {
        for (UIPageList::const_iterator i = mPages.begin(); i != mPages.end(); ++i)
        {
            UIPage *const page = *i;
            if (page->IsName(childName, static_cast<unsigned long>(length)))
            {
                if (!separator)
                    return page;
                UIBaseObject *const child = page->GetChild(childName + length + 1);
                if (child)
                    return child;
            }
        }
        if (!separator)
            return nullptr;
        separator = std::strchr(separator + 1, '.');
        length = separator ? static_cast<size_t>(separator - childName) : std::strlen(childName);
    }
}

bool UITabSet::RemoveChild(UIBaseObject *child)
{
    for (UIPageList::iterator i = mPages.begin(); i != mPages.end(); ++i)
    {
        if (*i == child)
        {
            mPages.erase(i);
            if (child == mActivePage)
                mActivePage = mPages.empty() ? nullptr : mPages.front();
            return true;
        }
    }
    return false;
}

// no type check in the 2005 build
void UITabSet::SelectChild(UIBaseObject *child) { mActivePage = static_cast<UIPage *>(child); }

void UITabSet::GetChildren(UIObjectList &out) const
{
    for (UIPageList::const_iterator i = mPages.begin(); i != mPages.end(); ++i)
        out.push_back(*i);
}

unsigned long UITabSet::GetChildCount() const { return static_cast<unsigned long>(mPages.size()); }

// the first page cannot move up / to the top, a later page that is the last cannot move down / to the bottom
bool UITabSet::CanChildMove(UIBaseObject *object, ChildMovementDirection direction)
{
    if (!object)
        return false;
    for (UIPageList::const_iterator i = mPages.begin(); i != mPages.end(); ++i)
    {
        if (*i != object)
            continue;
        if (i == mPages.begin())
        {
            if (direction == Up || direction == Top)
                return false;
        }
        else if (++i == mPages.end())
        {
            if (direction == Down || direction == Bottom)
                return false;
        }
        return true;
    }
    return false;
}

bool UITabSet::MoveChild(UIBaseObject *object, ChildMovementDirection direction)
{
    if (!object)
        return false;
    for (UIPageList::iterator i = mPages.begin(); i != mPages.end(); ++i)
    {
        UIPage *const page = *i;
        if (page != object)
            continue;
        switch (direction)
        {
        case Up:
            if (i != mPages.begin())
            {
                UIPageList::iterator before = i;
                --before;
                mPages.splice(before, mPages, i);
                return true;
            }
            break;
        case Top:
            if (i != mPages.begin())
            {
                mPages.splice(mPages.begin(), mPages, i);
                return true;
            }
            break;
        case Down:
        {
            UIPageList::iterator insertPoint = i;
            ++insertPoint;
            if (insertPoint != mPages.end())
                ++insertPoint;
            mPages.splice(insertPoint, mPages, i);
            return true;
        }
        case Bottom:
            mPages.splice(mPages.end(), mPages, i);
            return true;
        }
        return false;
    }
    return false;
}

void UITabSet::SetTemplate(UIBaseObject *tmpl) { AttachMember(mTemplate, tmpl); }

void UITabSet::SetStyle(UITabSetStyle *style) { AttachMember(mStyle, style); }

UIStyle *UITabSet::GetStyle() const { return mStyle; }
