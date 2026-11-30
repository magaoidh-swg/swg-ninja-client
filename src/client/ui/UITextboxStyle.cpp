// UITextboxStyle.cpp -- see UITextboxStyle.h.
#include "UITextboxStyle.h"

#include "UICursor.h"
#include "UIManager.h"
#include "UIPalette.h"
#include "UITextStyle.h"
#include "UITextStyleManager.h"
#include "UIUtils.h"

const char *const UITextboxStyle::TypeName = "TextboxStyle";

#define UI_TBS_NAME(n) const UILowerString UITextboxStyle::PropertyName::n(#n)
UI_TBS_NAME(CaratColor);
UI_TBS_NAME(CaratWidth);
UI_TBS_NAME(Cursor);
UI_TBS_NAME(DisabledGridStyle);
UI_TBS_NAME(DisabledTextStyle);
UI_TBS_NAME(NormalGridStyle);
UI_TBS_NAME(NormalTextStyle);
UI_TBS_NAME(TextPadding);
UI_TBS_NAME(SelectedGridStyle);
UI_TBS_NAME(SelectedTextStyle);
UI_TBS_NAME(SelectionColor);
UI_TBS_NAME(SelectionOpacity);
UI_TBS_NAME(TextColor);
UI_TBS_NAME(SoundKeyclick);
#undef UI_TBS_NAME

UITextboxStyle::UITextboxStyle()
    : mCaratColor(0, 0, 0, 255), mCaratWidth(1), mSelectionColor(255, 255, 255, 255), mSelectionOpacity(0.5f), mTextPadding(1, 1, 1, 1), mCursor(nullptr),
      mTextColor(0, 0, 0, 255)
{
    for (int i = 0; i < S_Count; ++i)
    {
        mGridStyles[i] = nullptr;
        mTextStyles[i] = nullptr;
    }
}

UITextboxStyle::~UITextboxStyle()
{
    for (int i = 0; i < S_Count; ++i)
    {
        SetTextStyle(i, nullptr);
        SetGridStyle(i, nullptr);
    }
    SetCursor(nullptr);
}

bool UITextboxStyle::IsA(const UITypeID type) const { return type == TUITextboxStyle || UIWidgetStyle::IsA(type); }
const char *UITextboxStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UITextboxStyle::Clone() const { return new UITextboxStyle; }

void UITextboxStyle::SetTextStyle(int state, UITextStyle *font)
{
    if (font)
        font->Attach(this);
    if (mTextStyles[state])
        mTextStyles[state]->Detach(this);
    mTextStyles[state] = font;
}

UITextStyle *UITextboxStyle::GetTextStyle(int state) const
{
    UITextStyle *font = mTextStyles[state];
    return font ? font : mTextStyles[S_Normal];
}

void UITextboxStyle::SetGridStyle(int state, UIBaseObject *grid)
{
    if (grid)
        grid->Attach(this);
    if (mGridStyles[state])
        mGridStyles[state]->Detach(this);
    mGridStyles[state] = grid;
}

UIBaseObject *UITextboxStyle::GetGridStyle(int state) const
{
    UIBaseObject *grid = mGridStyles[state];
    return grid ? grid : mGridStyles[S_Normal];
}

void UITextboxStyle::SetCursor(UICursor *cursor)
{
    if (cursor)
        cursor->Attach(this);
    if (mCursor)
        mCursor->Detach(this);
    mCursor = cursor;
}

int UITextboxStyle::GetGridState(const UILowerString &name)
{
    if (name == PropertyName::NormalGridStyle)
        return S_Normal;
    if (name == PropertyName::SelectedGridStyle)
        return S_Selected;
    return name != PropertyName::DisabledGridStyle ? 3 : S_Disabled;
}

int UITextboxStyle::GetTextState(const UILowerString &name)
{
    if (name == PropertyName::NormalTextStyle)
        return S_Normal;
    if (name == PropertyName::SelectedTextStyle)
        return S_Selected;
    return name != PropertyName::DisabledTextStyle ? 3 : S_Disabled;
}

void UITextboxStyle::PlayKeyclickSound() const
{
    if (!mSoundKeyclick.empty())
        UIManager::gUIManager().PlaySound(mSoundKeyclick.c_str());
}

void UITextboxStyle::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::Cursor);
    in.push_back(PropertyName::DisabledGridStyle);
    in.push_back(PropertyName::DisabledTextStyle);
    in.push_back(PropertyName::NormalGridStyle);
    in.push_back(PropertyName::NormalTextStyle);
    in.push_back(PropertyName::SelectedGridStyle);
    in.push_back(PropertyName::SelectedTextStyle);
    UIWidgetStyle::GetLinkPropertyNames(in);
}

void UITextboxStyle::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    UIPalette::AppendPropertyNames(TUITextboxStyle, in);
    in.push_back(PropertyName::CaratColor);
    in.push_back(PropertyName::CaratWidth);
    in.push_back(PropertyName::Cursor);
    in.push_back(PropertyName::DisabledGridStyle);
    in.push_back(PropertyName::DisabledTextStyle);
    in.push_back(PropertyName::NormalGridStyle);
    in.push_back(PropertyName::NormalTextStyle);
    in.push_back(PropertyName::TextPadding);
    in.push_back(PropertyName::SelectedGridStyle);
    in.push_back(PropertyName::SelectedTextStyle);
    in.push_back(PropertyName::SelectionColor);
    in.push_back(PropertyName::SelectionOpacity);
    in.push_back(PropertyName::TextColor);
    in.push_back(PropertyName::SoundKeyclick);
    UIWidgetStyle::GetPropertyNames(in, forCopy);
}

bool UITextboxStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    const int textState = GetTextState(name);
    if (textState != 3)
    {
        UITextStyle *font = UITextStyleManager::GetInstance().GetTextStyle(value);
        if (font || value.empty())
        {
            SetTextStyle(textState, font);
            return true;
        }
    }
    const int gridState = GetGridState(name);
    if (gridState != 3)
    {
        UIBaseObject *grid = GetObjectFromPath(value, TUIGridStyle);
        if (grid || value.empty())
        {
            SetGridStyle(gridState, grid);
            return true;
        }
    }
    if (name == PropertyName::CaratColor)
        return UIUtils::ParseColor(value, mCaratColor);
    if (name == PropertyName::CaratWidth)
        return UIUtils::ParseLong(value, mCaratWidth);
    if (name == PropertyName::Cursor)
    {
        UIBaseObject *cursor = GetObjectFromPath(value, TUICursor);
        if (cursor || value.empty())
        {
            SetCursor(static_cast<UICursor *>(cursor));
            return true;
        }
        return UIWidgetStyle::SetProperty(name, value);
    }
    if (name == PropertyName::SelectionColor)
        return UIUtils::ParseColor(value, mSelectionColor);
    if (name == PropertyName::SelectionOpacity)
        return UIUtils::ParseFloat(value, mSelectionOpacity);
    if (name == PropertyName::TextPadding)
        return UIUtils::ParseRect(value, mTextPadding);
    if (name == PropertyName::TextColor)
        return UIUtils::ParseColor(value, mTextColor);
    if (name == PropertyName::SoundKeyclick)
    {
        mSoundKeyclick = UIUnicode::wideToNarrow(value);
        return true;
    }
    UIPalette::TrySetProperty(*this, name, value);   // the result is ignored
    return UIWidgetStyle::SetProperty(name, value);
}

bool UITextboxStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    const int textState = GetTextState(name);
    if (textState != 3 && mTextStyles[textState])
    {
        value = mTextStyles[textState]->GetFontName();
        return true;
    }
    const int gridState = GetGridState(name);
    if (gridState != 3 && mGridStyles[gridState])
    {
        GetPathTo(value, mGridStyles[gridState]);
        return true;
    }
    if (name == PropertyName::CaratColor)
        return UIUtils::FormatColor(value, mCaratColor);
    if (name == PropertyName::CaratWidth)
        return UIUtils::FormatLong(value, mCaratWidth);
    if (name == PropertyName::Cursor)
    {
        if (!mCursor)
            return UIBaseObject::GetProperty(name, value);   // (the original calls the root implementation here)
        GetPathTo(value, mCursor);
        return true;
    }
    if (name == PropertyName::SelectionColor)
        return UIUtils::FormatColor(value, mSelectionColor);
    if (name == PropertyName::SelectionOpacity)
        return UIUtils::FormatFloat(value, mSelectionOpacity);
    if (name == PropertyName::TextPadding)
        return UIUtils::FormatRect(value, mTextPadding);
    if (name == PropertyName::TextColor)
        return UIUtils::FormatColor(value, mTextColor);
    if (name == PropertyName::SoundKeyclick)
    {
        value = UIUnicode::narrowToWide(mSoundKeyclick);
        return true;
    }
    return UIWidgetStyle::GetProperty(name, value);
}
