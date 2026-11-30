// UICheckbox.cpp -- see UICheckbox.h.  Floating point: the retail client runs x87 in 24-bit precision, i.e. single precision here.
#include "UICheckbox.h"

#include "UICanvas.h"
#include "UICheckboxStyle.h"
#include "UIEventCallback.h"
#include "UIImageStyle.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIPalette.h"
#include "UITextStyle.h"
#include "UIUtils.h"

#include <cwctype>

const char *const UICheckbox::TypeName = "Checkbox";

#define UI_CHECKBOX_NAME(n) const UILowerString UICheckbox::PropertyName::n(#n)
UI_CHECKBOX_NAME(Alignment);
UI_CHECKBOX_NAME(Checked);
UI_CHECKBOX_NAME(LocalText);
UI_CHECKBOX_NAME(MaxLines);
UI_CHECKBOX_NAME(OnSet);
UI_CHECKBOX_NAME(OnUnset);
UI_CHECKBOX_NAME(Radio);
UI_CHECKBOX_NAME(SetSound);
UI_CHECKBOX_NAME(Style);
UI_CHECKBOX_NAME(Text);
UI_CHECKBOX_NAME(TextColor);
UI_CHECKBOX_NAME(UnsetSound);
#undef UI_CHECKBOX_NAME

namespace
{
    // case-insensitive equality of a property value with an alignment name (the original also refuses an empty value)
    bool matchesName(const UIString &value, const UIString &name)
    {
        if (value.size() != name.size() || value.empty())
            return false;
        for (size_t i = 0; i < value.size(); ++i)
            if (std::towlower(static_cast<wint_t>(value[i])) != std::towlower(static_cast<wint_t>(name[i])))
                return false;
        return true;
    }
}

const UIString &UICheckbox::GetAlignmentName(int alignment)
{
    static const UIString left = UIUnicode::narrowToWide("Left");
    static const UIString right = UIUnicode::narrowToWide("Right");
    return alignment == A_right ? right : left;
}

UICheckbox::UICheckbox() : mStyle(nullptr), mChecked(false), mTextColor(UIColor::white), mRadio(false), mMaxLines(1), mAlignment(A_left) {}

UICheckbox::~UICheckbox() { SetStyle(nullptr); }

bool UICheckbox::IsA(const UITypeID type) const { return type == TUICheckbox || UIWidget::IsA(type); }
const char *UICheckbox::GetTypeName() const { return TypeName; }
UIBaseObject *UICheckbox::Clone() const { return new UICheckbox; }
UIStyle *UICheckbox::GetStyle() const { return mStyle; }
bool UICheckbox::CanSelect() const { return false; }
void UICheckbox::ResetLocalizedStrings() { SetText(mText); }

void UICheckbox::SetText(const UIString &text)
{
    if (&mText != &text)
        mText = text;
    UIManager::UpdateTooltip(mText, mLocalText);
}

void UICheckbox::SetLocalText(const UIString &text)
{
    if (&mLocalText != &text)
        mLocalText = text;
}

void UICheckbox::SetStyle(UICheckboxStyle *style)
{
    if (style)
        style->Attach(this);
    if (mStyle)
        mStyle->Detach(this);
    mStyle = style;
}

void UICheckbox::SetChecked(bool checked, bool sendCallback)
{
    if (mChecked != checked)
        ToggleChecked(false, sendCallback);
}

void UICheckbox::ToggleChecked(bool playSound, bool sendCallback)
{
    const UILowerString &soundProperty = mChecked ? PropertyName::UnsetSound : PropertyName::SetSound;
    if (playSound)
    {
        UINarrowString sound;
        if (!GetPropertyNarrow(soundProperty, sound) && mStyle)
            mStyle->GetPropertyNarrow(soundProperty, sound);
        if (!sound.empty())
            UIManager::gUIManager().PlaySound(sound.c_str());
    }
    const bool wasChecked = mChecked;
    mChecked = !wasChecked;
    if (!sendCallback)
        return;
    if (wasChecked)
        SendCallback(&UIEventCallback::OnCheckboxUnset, PropertyName::OnUnset);
    else
        SendCallback(&UIEventCallback::OnCheckboxSet, PropertyName::OnSet);
    SendCallback(&UIEventCallback::OnGenericSelectionChanged, UILowerString::null);
    UIString checked;
    UIUtils::FormatBoolean(checked, mChecked);
    SendDataChangedCallback(PropertyName::Checked, checked);
}

// Always reports the message as handled.
bool UICheckbox::ProcessMessage(const UIMessage &msg)
{
    if (!UIWidget::ProcessMessage(msg))
    {
        bool toggle = false;
        if (msg.Type == UIMessage::KeyDown)
            toggle = msg.Keystroke != UIMessage::Space;
        else if (msg.Type >= UIMessage::LeftMouseDown && msg.Type <= UIMessage::RightMouseDown)
            toggle = true;
        if (toggle && (!mRadio || !mChecked))
            ToggleChecked(true);
    }
    return true;
}

void UICheckbox::Render(UICanvas &canvas) const
{
    RenderDefault(canvas);
    if (!mStyle)
        return;

    int image;
    if (!IsEnabled())
        image = mChecked ? UICheckboxStyle::I_DisabledChecked : UICheckboxStyle::I_DisabledUnchecked;
    else if (!HasAttribute(BF_Selected))
        image = mChecked ? UICheckboxStyle::I_NormalChecked : UICheckboxStyle::I_NormalUnchecked;
    else
        image = mChecked ? UICheckboxStyle::I_SelectedChecked : UICheckboxStyle::I_SelectedUnchecked;

    UIImageStyle *imageStyle = mStyle->GetImage(image);
    UIPoint imagePoint(0, 0);
    if (imageStyle)
    {
        long width = imageStyle->GetWidth();
        if (width < 0)
            width = -width;
        if (mAlignment == A_right)
            imagePoint.x = GetSize().x - width;
        imageStyle->Render(UIManager::gUIManager().GetAnimationState(), canvas, imagePoint);
    }

    if (mLocalText.empty())
        return;
    UITextStyle *font = mStyle->GetFont(IsEnabled());
    if (!font)
        return;

    const UIColor savedColor = canvas.GetColor();
    canvas.ModifyColor(mTextColor);
    UIPoint textOffset(0, 0);
    mStyle->GetTextOffset(textOffset);
    int width = GetSize().x - textOffset.x;
    int alignment = UITextStyle::A_Left;
    if (mAlignment == A_right)
    {
        textOffset.x = 0;
        alignment = UITextStyle::A_Right;
    }
    font->RenderText(alignment, mLocalText, canvas, textOffset, &width, static_cast<int>(mMaxLines), true, false);
    UIColor restored = canvas.GetColor();
    restored.r = savedColor.r;
    restored.g = savedColor.g;
    restored.b = savedColor.b;
    canvas.SetColor(restored);
}

void UICheckbox::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::Style);
    in.push_back(PropertyName::Text);
    UIWidget::GetLinkPropertyNames(in);
}

void UICheckbox::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    UIPalette::AppendPropertyNames(TUICheckbox, in);
    in.push_back(PropertyName::Alignment);
    in.push_back(PropertyName::MaxLines);
    in.push_back(PropertyName::Checked);
    in.push_back(PropertyName::OnSet);
    in.push_back(PropertyName::OnUnset);
    in.push_back(PropertyName::Radio);
    in.push_back(PropertyName::SetSound);
    in.push_back(PropertyName::Style);
    in.push_back(PropertyName::Text);
    in.push_back(PropertyName::TextColor);
    in.push_back(PropertyName::UnsetSound);
    UIWidget::GetPropertyNames(in, forCopy);
}

// Checked is stored directly (no callbacks) and always reported as handled.
bool UICheckbox::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Checked)
    {
        UIUtils::ParseBoolean(value, mChecked);
        return true;
    }
    if (name == PropertyName::Style)
    {
        UIBaseObject *style = GetObjectFromPath(value, TUICheckboxStyle);
        if (style || value.empty())
        {
            SetStyle(static_cast<UICheckboxStyle *>(style));
            return true;
        }
        return UIWidget::SetProperty(name, value);
    }
    if (name == PropertyName::Text)
    {
        SetText(value);
        return true;
    }
    if (name == PropertyName::LocalText)
    {
        SetLocalText(value);
        return true;
    }
    if (name == PropertyName::TextColor)
        return UIUtils::ParseColor(value, mTextColor);
    if (name == PropertyName::Radio)
        return UIUtils::ParseBoolean(value, mRadio);
    if (name == PropertyName::MaxLines)
    {
        long lines = 0;
        if (!UIUtils::ParseLong(value, lines))
            return false;
        mMaxLines = lines;
        return true;
    }
    if (name == PropertyName::Alignment)
    {
        if (matchesName(value, GetAlignmentName(A_right)))
        {
            mAlignment = A_right;
            return true;
        }
        if (matchesName(value, GetAlignmentName(A_left)))
        {
            mAlignment = A_left;
            return true;
        }
        return false;
    }
    UIPalette::TrySetProperty(*this, name, value);   // the result is ignored
    return UIWidget::SetProperty(name, value);
}

bool UICheckbox::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Checked)
        return UIUtils::FormatBoolean(value, mChecked);
    if (name == PropertyName::Style)
    {
        if (mStyle)
        {
            GetPathTo(value, mStyle);
            return true;
        }
        return UIWidget::GetProperty(name, value);
    }
    if (name == PropertyName::Text)
    {
        GetText(value);
        return true;
    }
    if (name == PropertyName::LocalText)
    {
        GetLocalText(value);
        return true;
    }
    if (name == PropertyName::TextColor)
        return UIUtils::FormatColor(value, mTextColor);
    if (name == PropertyName::Radio)
        return UIUtils::FormatBoolean(value, mRadio);
    if (name == PropertyName::MaxLines)
        return UIUtils::FormatLong(value, mMaxLines);
    if (name == PropertyName::Alignment)
    {
        value = GetAlignmentName(mAlignment == A_right ? A_right : A_left);
        return true;
    }
    return UIWidget::GetProperty(name, value);
}
