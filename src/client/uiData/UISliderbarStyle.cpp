// UISliderbarStyle.cpp -- see UISliderbarStyle.h.
#include "UISliderbarStyle.h"

#include "UIButtonStyle.h"
#include "UIUtils.h"

#include <cstring>
#include <string>

#ifdef _MSC_VER
#define SWG_STRNICMP _strnicmp
#else
#include <strings.h>
#define SWG_STRNICMP strncasecmp
#endif

const char *const UISliderbarStyle::TypeName = "SliderbarStyle";   // string

// the static UILowerString initialisers (globals, one per property name)
const UILowerString UISliderbarStyle::PropertyName::Layout("Layout");
const UILowerString UISliderbarStyle::PropertyName::ButtonStyleStart("ButtonStyleStart");
const UILowerString UISliderbarStyle::PropertyName::ButtonStyleEnd("ButtonStyleEnd");
const UILowerString UISliderbarStyle::PropertyName::ButtonStyleThumb("ButtonStyleThumb");
const UILowerString UISliderbarStyle::PropertyName::ButtonStyleTrack("ButtonStyleTrack");
const UILowerString UISliderbarStyle::PropertyName::ButtonStyleTrackDisabled("ButtonStyleDisabledTrack");
const UILowerString UISliderbarStyle::PropertyName::ButtonStyleOverlay("ButtonStyleOverlay");
const UILowerString UISliderbarStyle::PropertyName::ButtonLengthStart("ButtonLengthStart");
const UILowerString UISliderbarStyle::PropertyName::ButtonLengthEnd("ButtonLengthEnd");
const UILowerString UISliderbarStyle::PropertyName::ButtonLengthThumb("ButtonLengthThumb");
const UILowerString UISliderbarStyle::PropertyName::ButtonMarginStart("ButtonMarginStart");
const UILowerString UISliderbarStyle::PropertyName::ButtonMarginEnd("ButtonMarginEnd");
const UILowerString UISliderbarStyle::PropertyName::ButtonMarginThumb("ButtonMarginThumb");
const UILowerString UISliderbarStyle::PropertyName::ButtonMarginTrack("ButtonMarginTrack");
const UILowerString UISliderbarStyle::PropertyName::ButtonMarginTrackDisabled("ButtonMarginDisabledTrack");
const UILowerString UISliderbarStyle::PropertyName::ButtonMarginOverlay("ButtonMarginOverlay");

UISliderbarStyle::UISliderbarStyle() : mLayout(UIUtils::L_horizontal)
{
    for (int i = 0; i < BT_numButtonTypes; ++i)
    {
        mButtonStyles[i] = nullptr;
        mButtonMargins[i] = UIRect(0, 0, 0, 0);
        mButtonLengths[i] = 0;
    }
}

// releases the six button styles
UISliderbarStyle::~UISliderbarStyle()
{
    for (int i = 0; i < BT_numButtonTypes; ++i)
        SetButtonStyle(static_cast<ButtonType>(i), nullptr);
}

bool UISliderbarStyle::IsA(const UITypeID type) const { return type == TUISliderbarStyle || UIWidgetStyle::IsA(type); }

const char *UISliderbarStyle::GetTypeName() const { return TypeName; }

UIBaseObject *UISliderbarStyle::Clone() const { return new UISliderbarStyle; }

void UISliderbarStyle::SetButtonStyle(ButtonType type, UIButtonStyle *style)
{
    if (AttachMember(mButtonStyles[type], style))
        FireStyleChanged();
}

void UISliderbarStyle::SetButtonMargin(ButtonType type, const UIRect &rect)
{
    if (mButtonMargins[type] != rect)
    {
        mButtonMargins[type] = rect;
        FireStyleChanged();
    }
}

void UISliderbarStyle::SetButtonLength(ButtonType type, long length)
{
    if (mButtonLengths[type] != length)
    {
        mButtonLengths[type] = length;
        FireStyleChanged();
    }
}

void UISliderbarStyle::SetLayout(UIUtils::Layout layout)
{
    if (layout != mLayout)
    {
        mLayout = layout;
        FireStyleChanged();
    }
}

void UISliderbarStyle::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PropertyName::ButtonStyleStart);
    out.push_back(PropertyName::ButtonStyleEnd);
    out.push_back(PropertyName::ButtonStyleThumb);
    out.push_back(PropertyName::ButtonStyleTrack);
    out.push_back(PropertyName::ButtonStyleTrackDisabled);
    out.push_back(PropertyName::ButtonStyleOverlay);
    out.push_back(PropertyName::ButtonLengthStart);
    out.push_back(PropertyName::ButtonLengthEnd);
    out.push_back(PropertyName::ButtonLengthThumb);
    out.push_back(PropertyName::ButtonMarginStart);
    out.push_back(PropertyName::ButtonMarginEnd);
    out.push_back(PropertyName::ButtonMarginThumb);
    out.push_back(PropertyName::ButtonMarginTrack);
    out.push_back(PropertyName::ButtonMarginTrackDisabled);
    out.push_back(PropertyName::ButtonMarginOverlay);
    UIWidgetStyle::GetLinkPropertyNames(out);
}

void UISliderbarStyle::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PropertyName::Layout);
    out.push_back(PropertyName::ButtonStyleStart);
    out.push_back(PropertyName::ButtonStyleEnd);
    out.push_back(PropertyName::ButtonStyleThumb);
    out.push_back(PropertyName::ButtonStyleTrack);
    out.push_back(PropertyName::ButtonStyleTrackDisabled);
    out.push_back(PropertyName::ButtonStyleOverlay);
    out.push_back(PropertyName::ButtonLengthStart);
    out.push_back(PropertyName::ButtonLengthEnd);
    out.push_back(PropertyName::ButtonLengthThumb);
    out.push_back(PropertyName::ButtonMarginStart);
    out.push_back(PropertyName::ButtonMarginEnd);
    out.push_back(PropertyName::ButtonMarginThumb);
    out.push_back(PropertyName::ButtonMarginTrack);
    out.push_back(PropertyName::ButtonMarginTrackDisabled);
    out.push_back(PropertyName::ButtonMarginOverlay);
    UIWidgetStyle::GetPropertyNames(out, forCopy);
}

// a style reference that neither resolves nor is empty is skipped; the style case then falls through to UIWidgetStyle::SetProperty
bool UISliderbarStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Layout)
        return UIUtils::ParseLayout(value, mLayout);

    PropertyType ptype = PT_style;
    ButtonType btype = BT_start;
    if (FindPropertyInfo(name.c_str(), ptype, btype))
    {
        switch (ptype)
        {
        case PT_style:
        {
            UIBaseObject *const object = GetObjectFromPath(value, TUIButtonStyle);
            if (object != nullptr || value.empty())
                SetButtonStyle(btype, static_cast<UIButtonStyle *>(object));
            break;
        }
        case PT_length:
        {
            long length = 0;
            if (UIUtils::ParseLong(value, length))
            {
                SetButtonLength(btype, length);
                return true;
            }
            return false;
        }
        case PT_margin:
        {
            UIRect rect(0, 0, 0, 0);
            if (UIUtils::ParseRect(value, rect))
            {
                SetButtonMargin(btype, rect);
                return true;
            }
            return false;
        }
        default:
            break;
        }
    }
    return UIWidgetStyle::SetProperty(name, value);
}

bool UISliderbarStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Layout)
        return UIUtils::FormatLayout(value, mLayout);

    PropertyType ptype = PT_style;
    ButtonType btype = BT_start;
    if (FindPropertyInfo(name.c_str(), ptype, btype))
    {
        switch (ptype)
        {
        case PT_style:
            if (mButtonStyles[btype])
            {
                GetPathTo(value, mButtonStyles[btype]);
                return true;
            }
            break;
        case PT_length:
            return UIUtils::FormatLong(value, mButtonLengths[btype]);
        case PT_margin:
            return UIUtils::FormatRect(value, mButtonMargins[btype]);
        default:
            break;
        }
    }
    return UIWidgetStyle::GetProperty(name, value);
}

bool UISliderbarStyle::FindPropertyInfo(const char *str, PropertyType &ptype, ButtonType &btype)
{
    static const char *const prefixes[PT_numPropertyTypes] = { "style", "length", "margin" };
    static const char *const buttonTypeNames[BT_numButtonTypes] = { "start", "end", "thumb", "track", "disabledTrack", "overlay" };

    if (SWG_STRNICMP(str, "button", 6) != 0)
        return false;
    for (int i = 0; i < PT_numPropertyTypes; ++i)
    {
        const size_t prefixLength = std::strlen(prefixes[i]);
        if (SWG_STRNICMP(str + 6, prefixes[i], prefixLength) != 0)
            continue;
        ptype = static_cast<PropertyType>(i);
        for (int j = 0; j < BT_numButtonTypes; ++j)
        {
            if (SWG_STRNICMP(str + 6 + prefixLength, buttonTypeNames[j], std::strlen(buttonTypeNames[j])) == 0)
            {
                btype = static_cast<ButtonType>(j);
                return true;
            }
        }
    }
    return false;
}
