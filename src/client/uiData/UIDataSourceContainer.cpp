// UIDataSourceContainer.cpp -- see UIDataSourceContainer.h.
#include "UIDataSourceContainer.h"

#include <algorithm>
#include <cstring>
#include <string>

const char *const UIDataSourceContainer::TypeName = "DataSourceContainer";

UIDataSourceContainer::UIDataSourceContainer() : mDataSourceBaseList(new DataSourceBaseList) {}

// every child stops listening, loses its parent and is detached
UIDataSourceContainer::~UIDataSourceContainer()
{
    for (DataSourceBaseList::iterator it = mDataSourceBaseList->begin(); it != mDataSourceBaseList->end(); ++it)
    {
        (*it)->StopListening(this);
        (*it)->SetParent(nullptr);
        (*it)->Detach(this);
        *it = nullptr;
    }
    mDataSourceBaseList->clear();
    delete mDataSourceBaseList;
    mDataSourceBaseList = nullptr;
}

bool UIDataSourceContainer::IsA(const UITypeID type) const { return type == TUIDataSourceContainer || UIDataSourceBase::IsA(type); }

const char *UIDataSourceContainer::GetTypeName() const { return TypeName; }

UIBaseObject *UIDataSourceContainer::Clone() const { return new UIDataSourceContainer; }

bool UIDataSourceContainer::AddChild(UIBaseObject *object)
{
    if (!object->IsA(TUIDataSourceBase))
        return false;
    UIDataSourceBase *const base = static_cast<UIDataSourceBase *>(object);
    base->Attach(this);
    base->SetParent(this);
    base->Listen(this);
    mDataSourceBaseList->push_back(base);
    SendNotification(UINotification::ChildAdded, object);
    return true;
}

// only a data source whose parent is this container
bool UIDataSourceContainer::RemoveChild(UIBaseObject *object)
{
    if (!object->IsA(TUIDataSourceBase) || object->GetParent() != this)
        return false;
    UIDataSourceBase *const base = static_cast<UIDataSourceBase *>(object);
    mDataSourceBaseList->remove(base);
    base->StopListening(this);
    SendNotification(UINotification::ChildRemoved, object);
    object->SetParent(nullptr);
    object->Detach(this);
    return true;
}

// "a.b.c" paths: at every '.' the leading name must match a child whose own GetChild resolves the rest; the next '.' is tried when it does not
UIBaseObject *UIDataSourceContainer::GetChild(const char *name) const
{
    if (!name)
        return nullptr;
    const char *separator = std::strchr(name, '.');
    for (;;)
    {
        const size_t length = separator ? static_cast<size_t>(separator - name) : std::strlen(name);
        for (DataSourceBaseList::const_iterator it = mDataSourceBaseList->begin(); it != mDataSourceBaseList->end(); ++it)
        {
            UIBaseObject *const child = *it;
            if (child->IsName(name, static_cast<unsigned long>(length)))
            {
                if (!separator)
                    return child;
                if (UIBaseObject *const found = child->GetChild(name + length + 1))
                    return found;
            }
        }
        if (!separator)
            return nullptr;
        separator = std::strchr(separator + 1, '.');
    }
}

void UIDataSourceContainer::GetChildren(UIObjectList &out) const
{
    out.insert(out.end(), mDataSourceBaseList->begin(), mDataSourceBaseList->end());
}

unsigned long UIDataSourceContainer::GetChildCount() const { return static_cast<unsigned long>(mDataSourceBaseList->size()); }

bool UIDataSourceContainer::CanChildMove(UIBaseObject *child, ChildMovementDirection direction)
{
    if (!child || mDataSourceBaseList->empty())
        return false;
    switch (direction)
    {
    case Up:
    case Top:
        return child != mDataSourceBaseList->front();
    case Down:
    case Bottom:
        return child != mDataSourceBaseList->back();
    }
    return false;
}

bool UIDataSourceContainer::MoveChild(UIBaseObject *child, ChildMovementDirection direction)
{
    if (!child || mDataSourceBaseList->empty() || !child->IsA(TUIDataSourceBase))
        return false;
    UIDataSourceBase *const base = static_cast<UIDataSourceBase *>(child);
    DataSourceBaseList::iterator where = mDataSourceBaseList->end();
    switch (direction)
    {
    case Up:
    {
        if (base == mDataSourceBaseList->front())
            return false;
        DataSourceBaseList::iterator it = std::find(mDataSourceBaseList->begin(), mDataSourceBaseList->end(), base);
        if (it == mDataSourceBaseList->end())
            return false;   // the original erases the end() iterator here (undefined behaviour: it unlinks and frees the list head)
        where = it;
        --where;
        mDataSourceBaseList->erase(it);
        break;
    }
    case Top:
        if (base == mDataSourceBaseList->front())
            return false;
        mDataSourceBaseList->remove(base);
        where = mDataSourceBaseList->begin();
        break;
    case Down:
    {
        if (base == mDataSourceBaseList->back())
            return false;
        DataSourceBaseList::iterator it = std::find(mDataSourceBaseList->begin(), mDataSourceBaseList->end(), base);
        if (it == mDataSourceBaseList->end())
            return false;   // as above (original: undefined behaviour)
        where = it;
        ++where;
        mDataSourceBaseList->erase(it);
        break;
    }
    case Bottom:
        if (base == mDataSourceBaseList->back())
            return false;
        mDataSourceBaseList->remove(base);
        where = mDataSourceBaseList->end();
        break;
    default:
        return false;
    }
    if (where == mDataSourceBaseList->end())
        mDataSourceBaseList->push_back(base);
    else
        mDataSourceBaseList->insert(where, base);
    SendNotification(UINotification::ObjectChanged, this);
    return true;
}

// the children are released but no ChildRemoved notification is sent, only one ObjectChanged afterwards
void UIDataSourceContainer::Clear()
{
    for (DataSourceBaseList::iterator it = mDataSourceBaseList->begin(); it != mDataSourceBaseList->end(); ++it)
    {
        (*it)->StopListening(this);
        (*it)->SetParent(nullptr);
        (*it)->Detach(this);
        *it = nullptr;
    }
    mDataSourceBaseList->clear();
    SendNotification(UINotification::ObjectChanged, this);
}

UIDataSourceBase *UIDataSourceContainer::GetChildByPositionLinear(unsigned long position) const
{
    if (position >= mDataSourceBaseList->size())
        return nullptr;
    DataSourceBaseList::const_iterator it = mDataSourceBaseList->begin();
    std::advance(it, position);
    return *it;
}

// a child that already has a parent, or a negative position, is ignored; a position past the end appends the child WITHOUT attaching it
// parenting it or listening to it (as the original does), then ChildAdded is sent
void UIDataSourceContainer::AddChildByPosition(UIDataSourceBase *child, long position)
{
    if (position < 0 || child->GetParent() != nullptr)
        return;
    if (position < static_cast<long>(mDataSourceBaseList->size()))
    {
        DataSourceBaseList::iterator it = mDataSourceBaseList->begin();
        std::advance(it, position);
        child->Attach(this);
        child->SetParent(this);
        child->Listen(this);
        mDataSourceBaseList->insert(it, child);
    }
    else
        mDataSourceBaseList->push_back(child);
    SendNotification(UINotification::ChildAdded, child);
}

void UIDataSourceContainer::ResetLocalizedStrings()
{
    for (DataSourceBaseList::const_iterator it = mDataSourceBaseList->begin(); it != mDataSourceBaseList->end(); ++it)
        (*it)->ResetLocalizedStrings();
}

bool UIDataSourceContainer::SetProperty(const UILowerString &name, const UIString &value)
{
    const std::string &full = name.get();
    const std::string::size_type separator = full.find('.');
    if (separator != std::string::npos)
    {
        for (DataSourceBaseList::iterator it = mDataSourceBaseList->begin(); it != mDataSourceBaseList->end(); ++it)
        {
            UIDataSourceBase *const child = *it;
            if (child->IsName(full.c_str(), static_cast<unsigned long>(separator)))
                return child->SetProperty(UILowerString(full.c_str() + separator + 1), value);
        }
    }
    if (UIBaseObject::SetProperty(name, value))
        SendNotification(UINotification::ObjectChanged, this);
    return false;
}
