// UIRadialMenuStyle.cpp -- see UIRadialMenuStyle.h.
#include "UIRadialMenuStyle.h"

#include "UIButtonStyle.h"
#include "UIPopupMenuStyle.h"
#include "UIUtils.h"

const char *const UIRadialMenuStyle::TypeName = "RadialMenuStyle";   // string pointer

static_assert(TUIRadialMenuStyle == 0x34 && TUIWidgetStyle == 0x3e && TUIStyle == 0x2a && TUIButtonStyle == 0x2b && TUIPopupMenuStyle == 0x32,
              "ids hard-coded in UIRadialMenuStyle::IsA and the typed path lookups of SetProperty");

// the static UILowerString initialisers (one global per name)
#define UI_RMS_NAME(member, text) const UILowerString UIRadialMenuStyle::PropertyName::member(text)
UI_RMS_NAME(ButtonStyle_NW, "ButtonStyleNW");
UI_RMS_NAME(ButtonStyle_N, "ButtonStyleN");
UI_RMS_NAME(ButtonStyle_NE, "ButtonStyleNE");
UI_RMS_NAME(ButtonStyle_E, "ButtonStyleE");
UI_RMS_NAME(ButtonStyle_SE, "ButtonStyleSE");
UI_RMS_NAME(ButtonStyle_S, "ButtonStyleS");
UI_RMS_NAME(ButtonStyle_SW, "ButtonStyleSW");
UI_RMS_NAME(ButtonStyle_W, "ButtonStyleW");
UI_RMS_NAME(PopupStyle_NW, "PopupStyleNW");
UI_RMS_NAME(PopupStyle_N, "PopupStyleN");
UI_RMS_NAME(PopupStyle_NE, "PopupStyleNE");
UI_RMS_NAME(PopupStyle_E, "PopupStyleE");
UI_RMS_NAME(PopupStyle_SE, "PopupStyleSE");
UI_RMS_NAME(PopupStyle_S, "PopupStyleS");
UI_RMS_NAME(PopupStyle_SW, "PopupStyleSW");
UI_RMS_NAME(PopupStyle_W, "PopupStyleW");
UI_RMS_NAME(ItemHeight, "ItemHeight");
UI_RMS_NAME(ItemMargin, "ItemMargin");
UI_RMS_NAME(ItemRadius, "ItemRadius");
UI_RMS_NAME(ItemPopupTimeout, "ItemPopupTimeout");
#undef UI_RMS_NAME

typedef UIRadialMenuStyle::PropertyName PN;

UIRadialMenuStyle::UIRadialMenuStyle() : UIWidgetStyle(), mItemHeight(16), mItemMargin(8, 4), mItemPopupTimeout(10), mItemRadius(64)
{
    for (int i = 0; i < BST_NumButtonStyles; ++i)
    {
        mButtonStyles[i] = nullptr;
        mPopupStyles[i] = nullptr;
    }
}

UIRadialMenuStyle::~UIRadialMenuStyle()
{
    for (int i = 0; i < BST_NumButtonStyles; ++i)
    {
        SetButtonStyle(static_cast<ButtonStyleType>(i), nullptr);
        SetPopupStyle(static_cast<ButtonStyleType>(i), nullptr);
    }
}

bool UIRadialMenuStyle::IsA(const UITypeID type) const { return type == TUIRadialMenuStyle || UIWidgetStyle::IsA(type); }
const char *UIRadialMenuStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UIRadialMenuStyle::Clone() const { return new UIRadialMenuStyle; }

// the sixteen style links in alphabetical order (E N NE NW S SE SW W, buttons then popups), then the widget style links
void UIRadialMenuStyle::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PN::ButtonStyle_E);
    out.push_back(PN::ButtonStyle_N);
    out.push_back(PN::ButtonStyle_NE);
    out.push_back(PN::ButtonStyle_NW);
    out.push_back(PN::ButtonStyle_S);
    out.push_back(PN::ButtonStyle_SE);
    out.push_back(PN::ButtonStyle_SW);
    out.push_back(PN::ButtonStyle_W);
    out.push_back(PN::PopupStyle_E);
    out.push_back(PN::PopupStyle_N);
    out.push_back(PN::PopupStyle_NE);
    out.push_back(PN::PopupStyle_NW);
    out.push_back(PN::PopupStyle_S);
    out.push_back(PN::PopupStyle_SE);
    out.push_back(PN::PopupStyle_SW);
    out.push_back(PN::PopupStyle_W);
    UIWidgetStyle::GetLinkPropertyNames(out);
}

void UIRadialMenuStyle::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PN::ButtonStyle_E);
    out.push_back(PN::ButtonStyle_N);
    out.push_back(PN::ButtonStyle_NE);
    out.push_back(PN::ButtonStyle_NW);
    out.push_back(PN::ButtonStyle_S);
    out.push_back(PN::ButtonStyle_SE);
    out.push_back(PN::ButtonStyle_SW);
    out.push_back(PN::ButtonStyle_W);
    out.push_back(PN::PopupStyle_E);
    out.push_back(PN::PopupStyle_N);
    out.push_back(PN::PopupStyle_NE);
    out.push_back(PN::PopupStyle_NW);
    out.push_back(PN::PopupStyle_S);
    out.push_back(PN::PopupStyle_SE);
    out.push_back(PN::PopupStyle_SW);
    out.push_back(PN::PopupStyle_W);
    out.push_back(PN::ItemRadius);
    out.push_back(PN::ItemHeight);
    out.push_back(PN::ItemMargin);
    out.push_back(PN::ItemPopupTimeout);
    UIWidgetStyle::GetPropertyNames(out, forCopy);
}

UIRadialMenuStyle::ButtonStyleType UIRadialMenuStyle::LookupButtonStyleType(const UILowerString &name, bool &isButton)
{
    isButton = true;
    if (name == PN::ButtonStyle_N) return BST_N;
    if (name == PN::ButtonStyle_NE) return BST_NE;
    if (name == PN::ButtonStyle_NW) return BST_NW;
    if (name == PN::ButtonStyle_S) return BST_S;
    if (name == PN::ButtonStyle_SE) return BST_SE;
    if (name == PN::ButtonStyle_SW) return BST_SW;
    if (name == PN::ButtonStyle_E) return BST_E;
    if (name == PN::ButtonStyle_W) return BST_W;
    isButton = false;
    if (name == PN::PopupStyle_N) return BST_N;
    if (name == PN::PopupStyle_NE) return BST_NE;
    if (name == PN::PopupStyle_NW) return BST_NW;
    if (name == PN::PopupStyle_S) return BST_S;
    if (name == PN::PopupStyle_SE) return BST_SE;
    if (name == PN::PopupStyle_SW) return BST_SW;
    if (name == PN::PopupStyle_E) return BST_E;
    if (name == PN::PopupStyle_W) return BST_W;
    return BST_NumButtonStyles;
}

bool UIRadialMenuStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    bool isButton = false;
    const ButtonStyleType bst = LookupButtonStyleType(name, isButton);
    if (bst != BST_NumButtonStyles)
    {
        if (isButton)
        {
            UIButtonStyle *const style = static_cast<UIButtonStyle *>(GetObjectFromPath(value, TUIButtonStyle));
            if (style || value.empty())
                SetButtonStyle(bst, style);
        }
        else
        {
            UIPopupMenuStyle *const style = static_cast<UIPopupMenuStyle *>(GetObjectFromPath(value, TUIPopupMenuStyle));
            if (style || value.empty())
                SetPopupStyle(bst, style);
        }
        return UIWidgetStyle::SetProperty(name, value);
    }
    if (name == PN::ItemHeight)
        return UIUtils::ParseLong(value, mItemHeight);
    if (name == PN::ItemRadius)
    {
        if (!UIUtils::ParseLong(value, mItemRadius))
            return false;
        FireStyleChanged();
        return true;
    }
    if (name == PN::ItemMargin)
        return UIUtils::ParsePoint(value, mItemMargin);
    if (name == PN::ItemPopupTimeout)
    {
        long tmp = 0;
        if (!UIUtils::ParseLong(value, tmp))
            return false;
        mItemPopupTimeout = tmp < 0 ? 0 : static_cast<unsigned long>(tmp);
        return true;
    }
    return UIWidgetStyle::SetProperty(name, value);
}

bool UIRadialMenuStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    bool isButton = false;
    const ButtonStyleType bst = LookupButtonStyleType(name, isButton);
    if (bst != BST_NumButtonStyles)
    {
        if (isButton)
        {
            if (mButtonStyles[bst])
            {
                GetPathTo(value, mButtonStyles[bst]);
                return true;
            }
        }
        else if (mPopupStyles[bst])
        {
            GetPathTo(value, mPopupStyles[bst]);
            return true;
        }
    }
    else if (name == PN::ItemHeight)
        return UIUtils::FormatLong(value, mItemHeight);
    else if (name == PN::ItemRadius)
        return UIUtils::FormatLong(value, mItemRadius);
    else if (name == PN::ItemMargin)
        return UIUtils::FormatPoint(value, mItemMargin);
    else if (name == PN::ItemPopupTimeout)
        return UIUtils::FormatLong(value, static_cast<long>(mItemPopupTimeout));
    return UIWidgetStyle::GetProperty(name, value);
}

void UIRadialMenuStyle::SetButtonStyle(ButtonStyleType type, UIButtonStyle *style)
{
    AttachMember(mButtonStyles[type], style);
    FireStyleChanged();
}

void UIRadialMenuStyle::SetPopupStyle(ButtonStyleType type, UIPopupMenuStyle *style)
{
    AttachMember(mPopupStyles[type], style);
    FireStyleChanged();
}

void UIRadialMenuStyle::Link()
{
    UIWidgetStyle::Link();
    for (int i = 0; i < BST_NumButtonStyles; ++i)
    {
        if (mButtonStyles[i])
            mButtonStyles[i]->Link();
        if (mPopupStyles[i])
            mPopupStyles[i]->Link();
    }
}
