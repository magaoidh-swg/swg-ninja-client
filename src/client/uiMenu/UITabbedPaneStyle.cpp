// UITabbedPaneStyle.cpp -- see UITabbedPaneStyle.h.
#include "UITabbedPaneStyle.h"

#include "UIButtonStyle.h"

const char *const UITabbedPaneStyle::TypeName = "TabbedPaneStyle";

static_assert(TUITabbedPaneStyle == 0x3a && TUIWidgetStyle == 0x3e && TUIButtonStyle == 0x2b, "ids hard-coded in UITabbedPaneStyle");

const UILowerString UITabbedPaneStyle::PropertyName::ButtonStyle("ButtonStyle");
const UILowerString UITabbedPaneStyle::PropertyName::ButtonStyleLeft("ButtonStyleLeft");
const UILowerString UITabbedPaneStyle::PropertyName::ButtonStyleRight("ButtonStyleRight");

UITabbedPaneStyle::UITabbedPaneStyle() : UIWidgetStyle()
{
    mButtonStyle[BST_left] = nullptr;
    mButtonStyle[BST_middle] = nullptr;
    mButtonStyle[BST_right] = nullptr;
}

UITabbedPaneStyle::~UITabbedPaneStyle()
{
    SetButtonStyle(BST_left, nullptr);
    SetButtonStyle(BST_middle, nullptr);
    SetButtonStyle(BST_right, nullptr);
}

bool UITabbedPaneStyle::IsA(const UITypeID type) const { return type == TUITabbedPaneStyle || UIWidgetStyle::IsA(type); }
const char *UITabbedPaneStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UITabbedPaneStyle::Clone() const { return new UITabbedPaneStyle; }

void UITabbedPaneStyle::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(UITabbedPaneStyle::PropertyName::ButtonStyle);
    out.push_back(UITabbedPaneStyle::PropertyName::ButtonStyleLeft);
    out.push_back(UITabbedPaneStyle::PropertyName::ButtonStyleRight);
    UIWidgetStyle::GetLinkPropertyNames(out);
}

void UITabbedPaneStyle::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(UITabbedPaneStyle::PropertyName::ButtonStyle);
    out.push_back(UITabbedPaneStyle::PropertyName::ButtonStyleLeft);
    out.push_back(UITabbedPaneStyle::PropertyName::ButtonStyleRight);
    UIWidgetStyle::GetPropertyNames(out, forCopy);
}

// the style is applied when the path resolves (or the value is empty); the base class then handles the name as well (and stores the raw string)
bool UITabbedPaneStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    int slot = -1;
    if (name == UITabbedPaneStyle::PropertyName::ButtonStyle)
        slot = BST_middle;
    else if (name == UITabbedPaneStyle::PropertyName::ButtonStyleLeft)
        slot = BST_left;
    else if (name == UITabbedPaneStyle::PropertyName::ButtonStyleRight)
        slot = BST_right;
    if (slot >= 0)
    {
        UIButtonStyle *const style = static_cast<UIButtonStyle *>(GetObjectFromPath(value, TUIButtonStyle));
        if (style || value.empty())
            SetButtonStyle(static_cast<ButtonStyleType>(slot), style);
    }
    return UIWidgetStyle::SetProperty(name, value);
}

bool UITabbedPaneStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == UITabbedPaneStyle::PropertyName::ButtonStyle)
    {
        if (mButtonStyle[BST_middle])
        {
            GetPathTo(value, mButtonStyle[BST_middle]);
            return true;
        }
    }
    else if (name == UITabbedPaneStyle::PropertyName::ButtonStyleLeft)
    {
        if (mButtonStyle[BST_left])
        {
            GetPathTo(value, mButtonStyle[BST_left]);
            return true;
        }
    }
    else if (name == UITabbedPaneStyle::PropertyName::ButtonStyleRight)
    {
        if (mButtonStyle[BST_right])
        {
            GetPathTo(value, mButtonStyle[BST_right]);
            return true;
        }
    }
    return UIWidgetStyle::GetProperty(name, value);
}

void UITabbedPaneStyle::SetButtonStyle(ButtonStyleType type, UIButtonStyle *style) { AttachMember(mButtonStyle[type], style); }

void UITabbedPaneStyle::Link()
{
    UIWidgetStyle::Link();
    for (int i = 0; i < BST_numTypes; ++i)
        if (mButtonStyle[i])
            mButtonStyle[i]->Link();
}
