// UIData.cpp -- see UIData.h.
#include "UIData.h"

#include "UIManager.h"

const char *const UIData::TypeName = "Data";

UIData::UIData() : mGUID(0), mAccumulateNotifications(false), mHasChanged(false) {}

UIData::~UIData() {}

bool UIData::IsA(const UITypeID type) const { return type == TUIData || UIBaseObject::IsA(type); }

const char *UIData::GetTypeName() const { return TypeName; }

UIBaseObject *UIData::Clone() const { return new UIData; }

void UIData::setAccumulateNotifications(bool accumulate)
{
    mAccumulateNotifications = accumulate;
    if (accumulate)
        mHasChanged = false;
}

// a property whose name does not start with "local" also maintains its localized twin "local<name>": the value is run through
// UIManager::LocalizeString (an "@table:key" reference is resolved); when the result differs from the value it is stored, otherwise the twin is removed.
bool UIData::SetProperty(const UILowerString &name, const UIString &value)
{
    if (!UIBaseObject::SetProperty(name, value))
        return false;

    if (!name.equals("local", 5))
    {
        const UILowerString localName(std::string("local") + name.get());
        UIString localized;
        UIManager::gUIManager().LocalizeString(value, localized);
        if (localized == value)
            UIBaseObject::RemoveProperty(localName);
        else
            UIBaseObject::SetProperty(localName, localized);
    }

    mHasChanged = true;
    if (!mAccumulateNotifications)
        SendNotification(UINotification::ObjectChanged, this);
    return true;
}

// removing a property removes its localized twin as well
bool UIData::RemoveProperty(const UILowerString &name)
{
    bool removedTwin = false;
    if (!name.equals("local", 5))
        removedTwin = RemoveProperty(UILowerString(std::string("local") + name.get()));
    const bool removed = UIBaseObject::RemoveProperty(name);
    if (!removed && !removedTwin)
        return false;
    mHasChanged = true;
    return true;
}

// re-runs SetProperty on a copy of every non-"local" property so that the localized twins are rebuilt; notifications are accumulated
void UIData::ResetLocalizedStrings()
{
    setAccumulateNotifications(true);
    if (!GetPropertyMap())
        return;
    const UIPropertyNameMap copy = *GetPropertyMap();
    for (UIPropertyNameMap::const_iterator it = copy.begin(); it != copy.end(); ++it)
    {
        if (!it->first.equals("local", 5))
            SetProperty(it->first, it->second);
    }
    setAccumulateNotifications(false);
}

void UIData::Link() { ResetLocalizedStrings(); }
