// UICheckboxStyle.cpp -- see UICheckboxStyle.h.
#include "UICheckboxStyle.h"

#include "UIImageStyle.h"
#include "UITextStyle.h"
#include "UITextStyleManager.h"
#include "UIUtils.h"

const char *const UICheckboxStyle::TypeName = "CheckboxStyle";

#define UI_CBS_NAME(n) const UILowerString UICheckboxStyle::PropertyName::n(#n)
UI_CBS_NAME(NormalTextStyle);
UI_CBS_NAME(NormalUncheckedImage);
UI_CBS_NAME(NormalCheckedImage);
UI_CBS_NAME(SelectedUncheckedImage);
UI_CBS_NAME(SelectedCheckedImage);
UI_CBS_NAME(DisabledTextStyle);
UI_CBS_NAME(DisabledUncheckedImage);
UI_CBS_NAME(DisabledCheckedImage);
UI_CBS_NAME(TextOffset);
UI_CBS_NAME(SetSound);
UI_CBS_NAME(UnsetSound);
#undef UI_CBS_NAME

namespace
{
    const int kFallback[UICheckboxStyle::I_Count] = { 0, 1, 0, 1, 0, 1 };
}

UICheckboxStyle::UICheckboxStyle() : mTextOffset(0, 0), mNormalFont(nullptr), mDisabledFont(nullptr)
{
    for (int i = 0; i < I_Count; ++i)
        mImages[i] = nullptr;
}

UICheckboxStyle::~UICheckboxStyle()
{
    SetFont(true, nullptr);
    SetFont(false, nullptr);
    for (int i = 0; i < I_Count; ++i)
        SetImage(i, nullptr);
}

bool UICheckboxStyle::IsA(const UITypeID type) const { return type == TUICheckboxStyle || UIWidgetStyle::IsA(type); }
const char *UICheckboxStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UICheckboxStyle::Clone() const { return new UICheckboxStyle; }

void UICheckboxStyle::SetFont(bool normal, UITextStyle *font)
{
    UITextStyle *&slot = normal ? mNormalFont : mDisabledFont;
    if (font)
        font->Attach(this);
    if (slot)
        slot->Detach(this);
    slot = font;
}

UITextStyle *UICheckboxStyle::GetFont(bool normal) const
{
    if (normal || !mDisabledFont)
        return mNormalFont;
    return mDisabledFont;
}

void UICheckboxStyle::SetImage(int slot, UIImageStyle *image)
{
    if (image)
        image->Attach(this);
    if (mImages[slot])
        mImages[slot]->Detach(this);
    mImages[slot] = image;
}

UIImageStyle *UICheckboxStyle::GetImage(int slot) const
{
    UIImageStyle *image = mImages[slot];
    if (!image)
        image = mImages[kFallback[slot]];
    return image;
}

bool UICheckboxStyle::GetSlotForPropertyName(const UILowerString &name, int &slot)
{
    if (name == PropertyName::NormalUncheckedImage)
    {
        slot = I_NormalUnchecked;
        return true;
    }
    if (name == PropertyName::NormalCheckedImage)
    {
        slot = I_NormalChecked;
        return true;
    }
    if (name == PropertyName::SelectedUncheckedImage)
    {
        slot = I_SelectedUnchecked;
        return true;
    }
    if (name == PropertyName::SelectedCheckedImage)
    {
        slot = I_SelectedChecked;
        return true;
    }
    if (name == PropertyName::DisabledUncheckedImage)
    {
        slot = I_DisabledUnchecked;
        return true;
    }
    if (name == PropertyName::DisabledCheckedImage)
    {
        slot = I_DisabledChecked;
        return true;
    }
    return false;
}

void UICheckboxStyle::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::NormalTextStyle);
    in.push_back(PropertyName::NormalUncheckedImage);
    in.push_back(PropertyName::NormalCheckedImage);
    in.push_back(PropertyName::SelectedUncheckedImage);
    in.push_back(PropertyName::SelectedCheckedImage);
    in.push_back(PropertyName::DisabledTextStyle);
    in.push_back(PropertyName::DisabledUncheckedImage);
    in.push_back(PropertyName::DisabledCheckedImage);
    UIWidgetStyle::GetLinkPropertyNames(in);
}

void UICheckboxStyle::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::NormalTextStyle);
    in.push_back(PropertyName::NormalUncheckedImage);
    in.push_back(PropertyName::NormalCheckedImage);
    in.push_back(PropertyName::SelectedUncheckedImage);
    in.push_back(PropertyName::SelectedCheckedImage);
    in.push_back(PropertyName::DisabledTextStyle);
    in.push_back(PropertyName::DisabledUncheckedImage);
    in.push_back(PropertyName::DisabledCheckedImage);
    in.push_back(PropertyName::TextOffset);
    in.push_back(PropertyName::SetSound);
    in.push_back(PropertyName::UnsetSound);
    UIWidgetStyle::GetPropertyNames(in, forCopy);
}

bool UICheckboxStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    int slot = 0;
    if (GetSlotForPropertyName(name, slot))
    {
        UIBaseObject *image = GetObjectFromPath(value, TUIImageStyle);
        if (image || value.empty())
        {
            SetImage(slot, static_cast<UIImageStyle *>(image));
            return true;
        }
    }
    else if (name == PropertyName::NormalTextStyle || name == PropertyName::DisabledTextStyle)
    {
        UITextStyle *font = UITextStyleManager::GetInstance().GetTextStyle(value);
        if (font || value.empty())
        {
            SetFont(name == PropertyName::NormalTextStyle, font);
            return true;
        }
    }
    else if (name == PropertyName::TextOffset)
    {
        return UIUtils::ParsePoint(value, mTextOffset);
    }
    return UIWidgetStyle::SetProperty(name, value);
}

bool UICheckboxStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    int slot = 0;
    if (GetSlotForPropertyName(name, slot))
    {
        if (mImages[slot])
        {
            GetPathTo(value, mImages[slot]);
            return true;
        }
    }
    else if (name == PropertyName::NormalTextStyle)
    {
        if (mNormalFont)
        {
            value = mNormalFont->GetFontName();
            return true;
        }
    }
    else if (name == PropertyName::DisabledTextStyle)
    {
        if (mDisabledFont)
        {
            value = mDisabledFont->GetFontName();
            return true;
        }
    }
    else if (name == PropertyName::TextOffset)
    {
        return UIUtils::FormatPoint(value, mTextOffset);
    }
    return UIWidgetStyle::GetProperty(name, value);
}
