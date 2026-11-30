// UIListboxStyle.cpp -- see UIListboxStyle.h.
#include "UIListboxStyle.h"

const char *const UIListboxStyle::TypeName = "ListboxStyle";   // string

const UILowerString UIListboxStyle::PropertyName::Layout("Layout");
const UILowerString UIListboxStyle::PropertyName::GridStyle("GridStyle");

UIListboxStyle::UIListboxStyle() : mLayout(UIUtils::L_vertical), mGridStyle(nullptr) {}

UIListboxStyle::~UIListboxStyle() { SetGridStyle(nullptr); }

bool UIListboxStyle::IsA(const UITypeID type) const { return type == TUIListboxStyle || UIWidgetStyle::IsA(type); }

const char *UIListboxStyle::GetTypeName() const { return TypeName; }

UIBaseObject *UIListboxStyle::Clone() const { return new UIListboxStyle; }

// no early-out for the same object (reference taken before the old one is released)
void UIListboxStyle::SetGridStyle(UIBaseObject *gridStyle)
{
    if (gridStyle)
        gridStyle->Attach(this);
    if (mGridStyle)
        mGridStyle->Detach(this);
    mGridStyle = gridStyle;
}

void UIListboxStyle::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PropertyName::GridStyle);
    out.push_back(PropertyName::Layout);
    UIWidgetStyle::GetLinkPropertyNames(out);
}

void UIListboxStyle::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PropertyName::GridStyle);
    out.push_back(PropertyName::Layout);
    UIWidgetStyle::GetPropertyNames(out, forCopy);
}

bool UIListboxStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::GridStyle)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIGridStyle);
        if (object != nullptr || value.empty())
        {
            SetGridStyle(object);
            return true;
        }
    }
    else if (name == PropertyName::Layout)
    {
        UIUtils::ParseLayout(value, mLayout);
        return true;
    }
    return UIWidgetStyle::SetProperty(name, value);
}

bool UIListboxStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::GridStyle)
    {
        if (mGridStyle)
        {
            GetPathTo(value, mGridStyle);
            return true;
        }
    }
    else if (name == PropertyName::Layout)
        return UIUtils::FormatLayout(value, mLayout);
    return UIWidgetStyle::GetProperty(name, value);
}
