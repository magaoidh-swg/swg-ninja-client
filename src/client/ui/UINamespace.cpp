// UINamespace.cpp -- see UINamespace.h.
#include "UINamespace.h"

#include <algorithm>
#include <cstring>
#include <iterator>

const char *const UINamespace::TypeName = "Namespace";   // string

UINamespace::UINamespace() {}

UINamespace::~UINamespace()
{
    while (!mChildren.empty())
    {
        UIBaseObject *obj = mChildren.front();
        obj->SetParent(nullptr);
        obj->Detach(this);
        mChildren.pop_front();
    }
}

bool UINamespace::IsA(const UITypeID type) const { return type == TUINamespace || UIBaseObject::IsA(type); }
const char *UINamespace::GetTypeName() const { return TypeName; }
UIBaseObject *UINamespace::Clone() const { return new UINamespace; }

bool UINamespace::AddChild(UIBaseObject *child)
{
    if (child && !child->IsA(TUIWidget))
    {
        mChildren.push_back(child);
        child->SetParent(this);
        child->Attach(this);
        return true;
    }
    return false;
}

bool UINamespace::RemoveChild(UIBaseObject *child)
{
    for (UIObjectList::iterator i = mChildren.begin(); i != mChildren.end(); ++i)
    {
        if (*i == child)
        {
            mChildren.erase(i);
            child->SetParent(nullptr);
            child->Detach(this);
            return true;
        }
    }
    return false;
}

void UINamespace::GetChildren(UIObjectList &out) const { out.insert(out.end(), mChildren.begin(), mChildren.end()); }
unsigned long UINamespace::GetChildCount() const { return static_cast<unsigned long>(mChildren.size()); }

UIBaseObject *UINamespace::GetChildByPositionLinear(int pos)
{
    if (pos < 0 || pos >= static_cast<int>(mChildren.size()))
        return nullptr;
    UIObjectList::iterator it = mChildren.begin();
    std::advance(it, pos);
    return *it;
}

UIBaseObject *UINamespace::GetChild(const char *name) const
{
    const char *sep = std::strchr(name, '.');
    size_t len = sep ? static_cast<size_t>(sep - name) : std::strlen(name);
    for (;;)
    {
        for (UIObjectList::const_iterator i = mChildren.begin(); i != mChildren.end(); ++i)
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

bool UINamespace::CanChildMove(UIBaseObject *child, ChildMovementDirection direction)
{
    if (!child)
        return false;
    for (UIObjectList::const_iterator i = mChildren.begin(); i != mChildren.end(); ++i)
    {
        if (*i == child)
        {
            if (i == mChildren.begin())
            {
                if (direction == Up || direction == Top)
                    return false;
            }
            else if (++i == mChildren.end())
            {
                if (direction == Down || direction == Bottom)
                    return false;
            }
            return true;
        }
    }
    return false;
}

bool UINamespace::MoveChild(UIBaseObject *child, ChildMovementDirection direction)
{
    if (!child)
        return false;
    UIObjectList::iterator i = std::find(mChildren.begin(), mChildren.end(), child);
    if (i == mChildren.end())
        return false;
    UIBaseObject *o = *i;
    if (direction == Up)
    {
        if (i != mChildren.begin())
        {
            --i;
            mChildren.insert(i, o);
            mChildren.erase(++i);
            return true;
        }
    }
    else if (direction == Top)
    {
        if (i != mChildren.begin())
        {
            mChildren.insert(mChildren.begin(), o);
            mChildren.erase(i);
            return true;
        }
    }
    else if (direction == Down)
    {
        UIObjectList::iterator insertPoint = i;
        ++insertPoint;
        if (insertPoint != mChildren.end())
            ++insertPoint;
        mChildren.insert(insertPoint, o);
        mChildren.erase(i);
        return true;
    }
    else if (direction == Bottom)
    {
        if (o != mChildren.back())
        {
            mChildren.insert(mChildren.end(), o);
            mChildren.erase(i);
            return true;
        }
    }
    return false;
}

void UINamespace::MinimizeResources()
{
    for (UIObjectList::const_iterator i = mChildren.begin(); i != mChildren.end(); ++i)
        (*i)->MinimizeResources();
}

void UINamespace::Link()
{
    UIBaseObject::Link();
    for (UIObjectList::const_iterator i = mChildren.begin(); i != mChildren.end(); ++i)
        (*i)->Link();
}

void UINamespace::ResetLocalizedStrings()
{
    for (UIObjectList::iterator i = mChildren.begin(); i != mChildren.end(); ++i)
        (*i)->ResetLocalizedStrings();
}

bool UINamespace::SetProperty(const UILowerString &name, const UIString &value)
{
    const std::string &text = name.get();
    const size_t sep = text.find('.');
    if (!text.empty() && sep != std::string::npos)
    {
        for (UIObjectList::iterator o = mChildren.begin(); o != mChildren.end(); ++o)
        {
            UIBaseObject *obj = *o;
            if (obj->IsName(text.c_str(), static_cast<unsigned long>(sep)))
                return obj->SetProperty(UILowerString(text.c_str() + sep + 1), value);
        }
    }
    return UIBaseObject::SetProperty(name, value);
}
