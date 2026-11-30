// UIButtonStyle.cpp -- see UIButtonStyle.h.
#include "UIButtonStyle.h"

#include "UIPalette.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UITextStyleManager.h"
#include "UIUtils.h"

#include <cstring>

const char *const UIButtonStyle::TypeName = "ButtonStyle";

#define UI_BS_NAME(n) const UILowerString UIButtonStyle::PropertyName::n(#n)
UI_BS_NAME(NormalTextStyle);
UI_BS_NAME(NormalTextColor);
UI_BS_NAME(NormalIconColor);
UI_BS_NAME(SelectedTextStyle);
UI_BS_NAME(SelectedTextColor);
UI_BS_NAME(SelectedIconColor);
UI_BS_NAME(DisabledTextStyle);
UI_BS_NAME(DisabledTextColor);
UI_BS_NAME(DisabledIconColor);
UI_BS_NAME(PressedTextStyle);
UI_BS_NAME(PressedTextColor);
UI_BS_NAME(PressedIconColor);
UI_BS_NAME(MouseOverTextStyle);
UI_BS_NAME(MouseOverTextColor);
UI_BS_NAME(MouseOverIconColor);
UI_BS_NAME(PressSound);
UI_BS_NAME(ReleaseSound);
UI_BS_NAME(MouseOverSound);
UI_BS_NAME(TextCapital);
UI_BS_NAME(TextAlignment);
UI_BS_NAME(TextAlignmentVertical);
UI_BS_NAME(NormalTextMargin);
UI_BS_NAME(DisabledTextMargin);
UI_BS_NAME(PressedTextMargin);
UI_BS_NAME(MouseOverTextMargin);
UI_BS_NAME(SelectedTextMargin);
#undef UI_BS_NAME

UIButtonStyle::UIButtonStyle() : mTextAlignment(1), mTextAlignmentVertical(1), mTextCapital(false)
{
    for (int i = 0; i < S_Count; ++i)
    {
        mStates[i].font = nullptr;
        mStates[i].textColor = UIColor(255, 255, 255, 255);
        mStates[i].textMargin = UIRect(0, 0, 0, 0);
        mStates[i].iconColor = UIColor(255, 255, 255, 255);
    }
}

UIButtonStyle::~UIButtonStyle()
{
    for (int i = 0; i < S_Count; ++i)
        if (mStates[i].font)
            mStates[i].font->Detach(this);
}

bool UIButtonStyle::IsA(const UITypeID type) const { return type == TUIButtonStyle || UIWidgetStyle::IsA(type); }
const char *UIButtonStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UIButtonStyle::Clone() const { return new UIButtonStyle; }

void UIButtonStyle::SetFont(int state, UITextStyle *font)
{
    UITextStyle *&slot = mStates[state].font;
    if (font != slot)
    {
        if (font)
            font->Attach(this);
        if (slot)
            slot->Detach(this);
        slot = font;
    }
}

UITextStyle *UIButtonStyle::GetFont(int state) const
{
    UITextStyle *font = mStates[state].font;
    if (!font)
        font = mStates[S_Normal].font;
    return font;
}

// the prefixes are compared with _strnicmp (Normal / Selected / Disabled / MouseOver / Pressed), the rest with _stricmp against the
// matching "Normal..." name
bool UIButtonStyle::ParseStatePropertyName(const char *name, int &state, int &kind)
{
    struct Prefix { const char *text; int state; };
    static const Prefix prefixes[] = { { "Normal", S_Normal }, { "Selected", S_Selected }, { "Disabled", S_Disabled }, { "MouseOver", S_MouseOver },
                                       { "Pressed", S_Pressed } };
    size_t length = 0;
    bool found = false;
    for (size_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i)
    {
        const size_t n = std::strlen(prefixes[i].text);
        if (_strnicmp(name, prefixes[i].text, n) == 0)
        {
            state = prefixes[i].state;
            length = n;
            found = true;
            break;
        }
    }
    if (!found)
        return false;
    const char *rest = name + length;
    if (_stricmp(rest, "TextStyle") == 0)
    {
        kind = K_TextStyle;
        return true;
    }
    if (_stricmp(rest, "TextColor") == 0)
    {
        kind = K_TextColor;
        return true;
    }
    if (_stricmp(rest, "TextMargin") == 0)
    {
        kind = K_TextMargin;
        return true;
    }
    if (_stricmp(rest, "IconColor") == 0)
    {
        kind = K_IconColor;
        return true;
    }
    return false;
}

void UIButtonStyle::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::NormalTextStyle);
    in.push_back(PropertyName::SelectedTextStyle);
    in.push_back(PropertyName::DisabledTextStyle);
    in.push_back(PropertyName::PressedTextStyle);
    in.push_back(PropertyName::MouseOverTextStyle);
    UIWidgetStyle::GetLinkPropertyNames(in);
}

void UIButtonStyle::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    UIPalette::AppendPropertyNames(TUIButtonStyle, in);
    in.push_back(PropertyName::NormalTextStyle);
    in.push_back(PropertyName::NormalTextColor);
    in.push_back(PropertyName::NormalIconColor);
    in.push_back(PropertyName::SelectedTextStyle);
    in.push_back(PropertyName::SelectedTextColor);
    in.push_back(PropertyName::SelectedIconColor);
    in.push_back(PropertyName::DisabledTextStyle);
    in.push_back(PropertyName::DisabledTextColor);
    in.push_back(PropertyName::DisabledIconColor);
    in.push_back(PropertyName::PressedTextStyle);
    in.push_back(PropertyName::PressedTextColor);
    in.push_back(PropertyName::PressedIconColor);
    in.push_back(PropertyName::MouseOverTextStyle);
    in.push_back(PropertyName::MouseOverTextColor);
    in.push_back(PropertyName::MouseOverIconColor);
    in.push_back(PropertyName::PressSound);
    in.push_back(PropertyName::ReleaseSound);
    in.push_back(PropertyName::MouseOverSound);
    in.push_back(PropertyName::TextCapital);
    in.push_back(PropertyName::TextAlignment);
    in.push_back(PropertyName::TextAlignmentVertical);
    in.push_back(PropertyName::NormalTextMargin);
    in.push_back(PropertyName::DisabledTextMargin);
    in.push_back(PropertyName::PressedTextMargin);
    in.push_back(PropertyName::MouseOverTextMargin);
    in.push_back(PropertyName::SelectedTextMargin);
    UIWidgetStyle::GetPropertyNames(in, forCopy);
}

// The colour and margin parsers' results are ignored (the property is always reported as handled).
bool UIButtonStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    int state = 0;
    int kind = 0;
    if (ParseStatePropertyName(name.get().c_str(), state, kind))
    {
        switch (kind)
        {
        case K_TextStyle:
        {
            UITextStyle *font = UITextStyleManager::GetInstance().GetTextStyle(value);
            if (font || value.empty())
            {
                SetFont(state, font);
                return true;
            }
            break;
        }
        case K_TextColor:
            UIUtils::ParseColor(value, mStates[state].textColor);
            return true;
        case K_TextMargin:
            UIUtils::ParseRect(value, mStates[state].textMargin);
            return true;
        case K_IconColor:
            UIUtils::ParseColor(value, mStates[state].iconColor);
            return true;
        }
        return UIWidgetStyle::SetProperty(name, value);
    }
    if (name == PropertyName::TextAlignment)
    {
        int alignment = 0;
        if (!UITextStyle::ParseHorizontalAlignment(value, alignment))
            return false;
        mTextAlignment = static_cast<short>(alignment);
        return true;
    }
    if (name == PropertyName::TextCapital)
    {
        bool capital = false;
        if (!UIUtils::ParseBoolean(value, capital))
            return false;
        SetTextCapital(capital);
        return true;
    }
    if (name == PropertyName::TextAlignmentVertical)
    {
        int alignment = 0;
        if (!UIText::ParseVerticalAlignment(value, alignment))
            return false;
        mTextAlignmentVertical = static_cast<short>(alignment);
        return true;
    }
    UIPalette::TrySetProperty(*this, name, value);   // the result is ignored
    return UIWidgetStyle::SetProperty(name, value);
}

bool UIButtonStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    int state = 0;
    int kind = 0;
    if (ParseStatePropertyName(name.get().c_str(), state, kind))
    {
        switch (kind)
        {
        case K_TextStyle:
            if (mStates[state].font)
            {
                value = mStates[state].font->GetFontName();
                return true;
            }
            break;
        case K_TextColor:
            UIUtils::FormatColor(value, mStates[state].textColor);
            return true;
        case K_TextMargin:
            UIUtils::FormatRect(value, mStates[state].textMargin);
            return true;
        case K_IconColor:
            UIUtils::FormatColor(value, mStates[state].iconColor);
            return true;
        }
        return UIWidgetStyle::GetProperty(name, value);
    }
    if (name == PropertyName::TextAlignment)
    {
        UITextStyle::FormatHorizontalAlignment(value, mTextAlignment);
        return true;
    }
    if (name == PropertyName::TextCapital)
        return UIUtils::FormatBoolean(value, mTextCapital);
    if (name == PropertyName::TextAlignmentVertical)
    {
        UIText::FormatVerticalAlignment(value, mTextAlignmentVertical);
        return true;
    }
    return UIWidgetStyle::GetProperty(name, value);
}

void UIButtonStyle::Link()
{
    UIBaseObject::Link();
    for (int i = 0; i < S_Count; ++i)
        if (mStates[i].font)
            mStates[i].font->Link();
}
