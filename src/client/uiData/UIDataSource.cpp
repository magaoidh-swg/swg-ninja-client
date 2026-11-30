// UIDataSource.cpp -- see UIDataSource.h.
#include "UIDataSource.h"

#include "UIData.h"

#include <cstring>
#include <string>

#ifdef _MSC_VER
#define UIDATA_STRICMP _stricmp
#else
#include <strings.h>
#define UIDATA_STRICMP strcasecmp
#endif

const char *const UIDataSource::TypeName = "DataSource";

UIDataSource::UIDataSource() : mData(new UIDataList) {}

// the children are released from the back; each one stops listening, loses its parent and is detached
UIDataSource::~UIDataSource()
{
    while (!mData->empty())
    {
        UIData *const child = mData->back();
        child->StopListening(this);
        child->SetParent(nullptr);
        child->Detach(this);
        mData->pop_back();
    }
    delete mData;
    mData = nullptr;
}

bool UIDataSource::IsA(const UITypeID type) const { return type == TUIDataSource || UIDataSourceBase::IsA(type); }

const char *UIDataSource::GetTypeName() const { return TypeName; }

UIBaseObject *UIDataSource::Clone() const { return new UIDataSource; }

bool UIDataSource::AddChild(UIBaseObject *childToAdd)
{
    if (!childToAdd || !childToAdd->IsA(TUIData))
        return false;
    UIData *const data = static_cast<UIData *>(childToAdd);
    data->Attach(this);
    data->SetParent(this);
    data->Listen(this);
    mData->push_back(data);
    SendNotification(UINotification::ChildAdded, childToAdd);
    return true;
}

bool UIDataSource::RemoveChild(UIBaseObject *childToRemove)
{
    for (UIDataList::iterator it = mData->begin(); it != mData->end(); ++it)
    {
        if (static_cast<UIBaseObject *>(*it) == childToRemove)
        {
            (*it)->StopListening(this);
            mData->erase(it);
            SendNotification(UINotification::ChildRemoved, childToRemove);
            childToRemove->SetParent(nullptr);
            childToRemove->Detach(this);
            return true;
        }
    }
    return false;
}

// case-insensitive name compare
UIBaseObject *UIDataSource::GetChild(const char *childName) const
{
    for (UIDataList::const_iterator it = mData->begin(); it != mData->end(); ++it)
    {
        if (UIDATA_STRICMP((*it)->GetName().c_str(), childName) == 0)
            return *it;
    }
    return nullptr;
}

void UIDataSource::GetChildren(UIObjectList &out) const
{
    out.insert(out.end(), mData->begin(), mData->end());
}

unsigned long UIDataSource::GetChildCount() const { return static_cast<unsigned long>(mData->size()); }

// the first child cannot move Up / Top, the last one cannot move Down / Bottom; an unknown child cannot move
bool UIDataSource::CanChildMove(UIBaseObject *object, ChildMovementDirection direction)
{
    if (!object)
        return false;
    for (UIDataList::const_iterator it = mData->begin(); it != mData->end(); ++it)
    {
        if (static_cast<UIBaseObject *>(*it) == object)
        {
            if (it == mData->begin())
            {
                if (direction == Up || direction == Top)
                    return false;
            }
            else if (++it == mData->end())
            {
                if (direction == Down || direction == Bottom)
                    return false;
            }
            return true;
        }
    }
    return false;
}

bool UIDataSource::MoveChild(UIBaseObject *object, ChildMovementDirection direction)
{
    if (!object)
        return false;
    for (UIDataList::iterator it = mData->begin(); it != mData->end(); ++it)
    {
        UIData *const data = *it;
        if (static_cast<UIBaseObject *>(data) != object)
            continue;
        switch (direction)
        {
        case Up:
            if (it == mData->begin())
                return false;
            mData->insert(--it, data);
            mData->erase(++it);
            return true;
        case Top:
            if (it == mData->begin())
                return false;
            mData->insert(mData->begin(), data);
            mData->erase(it);
            return true;
        case Down:
        {
            UIDataList::iterator insertPoint = it;
            ++insertPoint;
            if (insertPoint != mData->end())
                ++insertPoint;
            mData->insert(insertPoint, data);
            mData->erase(it);
            return true;
        }
        case Bottom:
            mData->insert(mData->end(), data);
            mData->erase(it);
            return true;
        }
        return false;
    }
    return false;
}

void UIDataSource::UpdateChild(UIData *child, const UIData *newData)
{
    child->CopyPropertiesFrom(*newData);
    SendNotification(UINotification::ChildChanged, child);
}

// the first child is released (stop listening, notify ChildRemoved, no parent, detach) until the list is empty
void UIDataSource::Clear()
{
    while (!mData->empty())
    {
        UIData *const child = mData->front();
        mData->pop_front();
        child->StopListening(this);
        SendNotification(UINotification::ChildRemoved, child);
        child->SetParent(nullptr);
        child->Detach(this);
    }
}

UIData *UIDataSource::GetChildByPosition(unsigned long position) const
{
    if (position >= mData->size())
        return nullptr;
    UIDataList::const_iterator it = mData->begin();
    std::advance(it, position);
    return *it;
}

// every record with the GUID leaves the list (the last one found is kept) and is re-inserted before the record at `position`.
// DEVIATION (original defect, unobservable): after unlinking a match the original frees the node (to the STLport node allocator) and then
// reads the next link from the freed node (`mov esi, [esi]`), which the allocator has just overwritten with its free-list head; the retail
// loop would then walk the free list. This implementation continues with the real successor. The function has no caller and no vtable or pointer
// reference in the original, so the difference cannot be reached in the client.
// The differential test redirects the original's node allocator to the host malloc / free (tests/ui/UiOriginal.cpp), so it does not reproduce the
// free-list overwrite either.
bool UIDataSource::SetChildPositionByGUID(long guid, long position)
{
    UIData *found = nullptr;
    for (UIDataList::iterator it = mData->begin(); it != mData->end();)
    {
        if ((*it)->GetGUID() == guid)
        {
            found = *it;
            it = mData->erase(it);
        }
        else
            ++it;
    }
    if (!found)
        return false;
    UIDataList::iterator it = mData->begin();
    for (; it != mData->end() && position != 0; ++it, --position)
    {
    }
    mData->insert(it, found);
    return true;
}

void UIDataSource::AddChildByPosition(UIData *data, long position)
{
    UIDataList::iterator it = mData->begin();
    for (; it != mData->end() && position != 0; ++it, --position)
    {
    }
    data->Attach(this);
    data->SetParent(this);
    data->Listen(this);
    mData->insert(it, data);
    SendNotification(UINotification::ChildAdded, data);
}

void UIDataSource::ResetLocalizedStrings()
{
    bool notify = false;
    for (UIDataList::const_iterator it = mData->begin(); it != mData->end(); ++it)
    {
        UIData *const data = *it;
        data->ResetLocalizedStrings();
        if (notify || data->getHasChanged())
            notify = true;
    }
    if (notify)
        SendNotification(UINotification::ChildChanged, nullptr);
}

// "<record>.<property>" is forwarded to the record with that name; anything else is a property of the data source itself (and reports false)
bool UIDataSource::SetProperty(const UILowerString &name, const UIString &value)
{
    const std::string &full = name.get();
    const std::string::size_type separator = full.find('.');
    if (separator != std::string::npos)
    {
        for (UIDataList::iterator it = mData->begin(); it != mData->end(); ++it)
        {
            UIData *const data = *it;
            if (data->IsName(full.c_str(), static_cast<unsigned long>(separator)))
                return data->SetProperty(UILowerString(full.c_str() + separator + 1), value);
        }
    }
    if (UIBaseObject::SetProperty(name, value))
        SendNotification(UINotification::ObjectChanged, this);
    return false;
}
