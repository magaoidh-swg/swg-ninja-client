// UIWidgetStyle.cpp -- see UIWidgetStyle.h.
#include "UIWidgetStyle.h"

#include "UIUtils.h"
#include "UIWidgetRectangleStyles.h"

const UILowerString UIWidgetStyle::PropertyName::MarginHotSpot("MarginHotSpot");

namespace
{
    const UILowerString kOnShowEffector("OnShowEffector");
    const UILowerString kOnHideEffector("OnHideEffector");
    const UILowerString kOnEnableEffector("OnEnableEffector");
    const UILowerString kOnDisableEffector("OnDisableEffector");
}

UIWidgetStyle::UIWidgetStyle() : mRectangleStyles(new UIWidgetRectangleStyles), mMarginHotSpot(0, 0, 0, 0) {}

// UIStyle copy (the base class constructor copies name and properties through CopyPropertiesFrom), a new rectangle style set with the
// styles of `rhs` and a zero margin.  The original copies the eight slot pointers WITHOUT taking a reference (a refcount imbalance that frees a
// shared rectangle style early); here the references are taken.
UIWidgetStyle::UIWidgetStyle(const UIWidgetStyle &rhs) : UIStyle(rhs), UINotificationServer(), mRectangleStyles(new UIWidgetRectangleStyles), mMarginHotSpot(0, 0, 0, 0)
{
    for (int i = 0; i < UIWidgetRectangleStyles::S_Count; ++i)
        mRectangleStyles->SetStyle(i, rhs.mRectangleStyles->GetStyleAt(i));
}

UIWidgetStyle::~UIWidgetStyle()
{
    delete mRectangleStyles;
    mRectangleStyles = nullptr;
}

bool UIWidgetStyle::IsA(const UITypeID type) const { return type == TUIWidgetStyle || type == TUIStyle || type == TUIObject; }

void UIWidgetStyle::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    if (mRectangleStyles)
        UIWidgetRectangleStyles::GetLinkPropertyNames(in);
    UIBaseObject::GetLinkPropertyNames(in);
}

void UIWidgetStyle::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(kOnShowEffector);
    in.push_back(kOnHideEffector);
    in.push_back(kOnEnableEffector);
    in.push_back(kOnDisableEffector);
    in.push_back(PropertyName::MarginHotSpot);
    UIWidgetRectangleStyles::GetLinkPropertyNames(in);
    UIBaseObject::GetPropertyNames(in, forCopy);
}

void UIWidgetStyle::SetMarginHotSpot(const UIRect &margin)
{
    if (margin != mMarginHotSpot)
    {
        mMarginHotSpot = margin;
        FireStyleChanged();
    }
}

bool UIWidgetStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::MarginHotSpot)
    {
        UIRect margin(0, 0, 0, 0);
        if (!UIUtils::ParseRect(value, margin))
            return false;
        SetMarginHotSpot(margin);
        return true;
    }
    if (mRectangleStyles->SetProperty(*this, name, value))
        return true;
    return UIBaseObject::SetProperty(name, value);
}

bool UIWidgetStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::MarginHotSpot)
        return UIUtils::FormatRect(value, mMarginHotSpot);
    if (mRectangleStyles->GetProperty(*this, name, value))
        return true;
    return UIBaseObject::GetProperty(name, value);
}

void UIWidgetStyle::ApplyToWidget(UIBaseObject &target) const
{
    UIPropertyNameVector names;
    names.push_back(kOnShowEffector);
    names.push_back(kOnHideEffector);
    names.push_back(kOnEnableEffector);
    names.push_back(kOnDisableEffector);
    names.push_back(PropertyName::MarginHotSpot);
    UIString value;
    for (size_t i = 0; i < names.size(); ++i)
    {
        value.clear();
        if (GetProperty(names[i], value))
            target.SetProperty(names[i], value);
    }
    if (mRectangleStyles)
    {
        names.clear();
        UIWidgetRectangleStyles::GetLinkPropertyNames(names);
        for (size_t i = 0; i < names.size(); ++i)
        {
            value.clear();
            if (mRectangleStyles->GetProperty(target, names[i], value))
                target.SetProperty(names[i], value);
        }
    }
    target.Link();
}
