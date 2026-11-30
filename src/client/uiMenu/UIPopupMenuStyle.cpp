// UIPopupMenuStyle.cpp -- see UIPopupMenuStyle.h.
#include "UIPopupMenuStyle.h"

#include "UIButtonStyle.h"
#include "UIImageStyle.h"
#include "UIUtils.h"

const char *const UIPopupMenuStyle::TypeName = "PopupMenuStyle";

static_assert(TUIPopupMenuStyle == 0x32 && TUIImageStyle == 0x2f && TUIButtonStyle == 0x2b, "ids hard-coded in UIPopupMenuStyle");

const UILowerString UIPopupMenuStyle::PropertyName::ButtonStyle("ButtonStyle");
const UILowerString UIPopupMenuStyle::PropertyName::ButtonStyleLabel("ButtonStyleLabel");
const UILowerString UIPopupMenuStyle::PropertyName::ItemHeight("ItemHeight");
const UILowerString UIPopupMenuStyle::PropertyName::BackgroundOpacity("BackgroundOpacity");
const UILowerString UIPopupMenuStyle::PropertyName::IconSubmenu("IconSubmenu");

typedef UIPopupMenuStyle::PropertyName PN;

UIPopupMenuStyle::UIPopupMenuStyle() : UIWidgetStyle(), mButtonStyle(nullptr), mButtonStyleLabel(nullptr), mItemHeight(16), mBackgroundOpacity(1.0f), mIconSubmenu(nullptr) {}

UIPopupMenuStyle::~UIPopupMenuStyle()
{
    SetButtonStyle(nullptr);
    SetButtonStyleLabel(nullptr);
    SetIconSubmenu(nullptr);
}

bool UIPopupMenuStyle::IsA(const UITypeID type) const { return type == TUIPopupMenuStyle || UIWidgetStyle::IsA(type); }
const char *UIPopupMenuStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UIPopupMenuStyle::Clone() const { return new UIPopupMenuStyle; }

void UIPopupMenuStyle::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PN::ButtonStyle);
    out.push_back(PN::ButtonStyleLabel);
    out.push_back(PN::IconSubmenu);
    UIWidgetStyle::GetLinkPropertyNames(out);
}

void UIPopupMenuStyle::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PN::ButtonStyle);
    out.push_back(PN::ButtonStyleLabel);
    out.push_back(PN::ItemHeight);
    out.push_back(PN::BackgroundOpacity);
    out.push_back(PN::IconSubmenu);
    UIWidgetStyle::GetPropertyNames(out, forCopy);
}

// a link that resolves (or is empty) is applied and its raw string property dropped (vtable slot 9 = RemoveProperty)
bool UIPopupMenuStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PN::ButtonStyle)
    {
        UIButtonStyle *const style = static_cast<UIButtonStyle *>(GetObjectFromPath(value, TUIButtonStyle));
        if (style || value.empty())
        {
            SetButtonStyle(style);
            RemoveProperty(name);
            return true;
        }
    }
    else if (name == PN::ButtonStyleLabel)
    {
        UIButtonStyle *const style = static_cast<UIButtonStyle *>(GetObjectFromPath(value, TUIButtonStyle));
        if (style || value.empty())
        {
            SetButtonStyleLabel(style);
            RemoveProperty(name);
            return true;
        }
    }
    else if (name == PN::ItemHeight)
        return UIUtils::ParseLong(value, mItemHeight);
    else if (name == PN::BackgroundOpacity)
        return UIUtils::ParseFloat(value, mBackgroundOpacity);
    else if (name == PN::IconSubmenu)
    {
        UIImageStyle *const style = static_cast<UIImageStyle *>(GetObjectFromPath(value, TUIImageStyle));
        if (style || value.empty())
        {
            SetIconSubmenu(style);
            RemoveProperty(name);
            return true;
        }
    }
    return UIWidgetStyle::SetProperty(name, value);
}

bool UIPopupMenuStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PN::ButtonStyle)
    {
        if (mButtonStyle)
        {
            GetPathTo(value, mButtonStyle);
            return true;
        }
    }
    else if (name == PN::ButtonStyleLabel)
    {
        if (mButtonStyleLabel)
        {
            GetPathTo(value, mButtonStyleLabel);
            return true;
        }
    }
    else if (name == PN::ItemHeight)
        return UIUtils::FormatLong(value, mItemHeight);
    else if (name == PN::BackgroundOpacity)
        return UIUtils::FormatFloat(value, mBackgroundOpacity);
    else if (name == PN::IconSubmenu)
    {
        if (mIconSubmenu)
        {
            GetPathTo(value, mIconSubmenu);
            return true;
        }
    }
    return UIWidgetStyle::GetProperty(name, value);
}

void UIPopupMenuStyle::SetButtonStyle(UIButtonStyle *style) { AttachMember(mButtonStyle, style); }
void UIPopupMenuStyle::SetButtonStyleLabel(UIButtonStyle *style) { AttachMember(mButtonStyleLabel, style); }
void UIPopupMenuStyle::SetIconSubmenu(UIImageStyle *icon) { AttachMember(mIconSubmenu, icon); }

void UIPopupMenuStyle::Link()
{
    UIWidgetStyle::Link();
    if (mButtonStyle)
        mButtonStyle->Link();
    if (mButtonStyleLabel)
        mButtonStyleLabel->Link();
}
