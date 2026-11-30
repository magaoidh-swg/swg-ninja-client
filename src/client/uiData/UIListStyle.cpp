// UIListStyle.cpp -- see UIListStyle.h.
#include "UIListStyle.h"

#include "UIImage.h"
#include "UIPalette.h"
#include "UIText.h"
#include "UIUtils.h"

const char *const UIListStyle::TypeName = "ListStyle";

// the static initialisers 0x1176?..
const UILowerString UIListStyle::PropertyName::BackgroundColor("BackgroundColor");
const UILowerString UIListStyle::PropertyName::BackgroundOpacity("BackgroundOpacity");
const UILowerString UIListStyle::PropertyName::CellHeight("CellHeight");
const UILowerString UIListStyle::PropertyName::CellPadding("CellPadding");
const UILowerString UIListStyle::PropertyName::DefaultTextColor("DefaultTextColor");
const UILowerString UIListStyle::PropertyName::DefaultTextStyle("DefaultTextStyle");
const UILowerString UIListStyle::PropertyName::GridColor("GridColor");
const UILowerString UIListStyle::PropertyName::Margin("Margin");
const UILowerString UIListStyle::PropertyName::SelectionColorBackground("SelectionColorBackground");
const UILowerString UIListStyle::PropertyName::SelectionColorRect("SelectionColorRect");
const UILowerString UIListStyle::PropertyName::SelectionTextColor("SelectionTextColor");

UIListStyle::UIListStyle()
    : mGridColor(UIColor::black), mCellHeight(16), mCellPadding(2, 2), mDefaultRendererText(new UIText), mDefaultRendererImage(new UIImage),
      mSelectionColorBackground(0xff, 0xff, 0x88), mSelectionColorRect(0xff, 0x55, 0xcc), mSelectionTextColor(0x00, 0x00, 0xff),
      mDefaultTextColor(UIColor::white), mMargin(0, 0, 0, 0), mBackgroundColor(0x33, 0x55, 0x66), mBackgroundOpacity(0.8f)
{
    mDefaultRendererText->Attach(this);
    mDefaultRendererImage->Attach(this);
}

UIListStyle::~UIListStyle()
{
    mDefaultRendererText->Detach(this);
    mDefaultRendererImage->Detach(this);
}

bool UIListStyle::IsA(const UITypeID type) const { return type == TUIListStyle || UIWidgetStyle::IsA(type); }

const char *UIListStyle::GetTypeName() const { return TypeName; }

UIBaseObject *UIListStyle::Clone() const { return new UIListStyle; }

// the original calls UIWidgetStyle::GetPropertyNames here, not GetLinkPropertyNames
void UIListStyle::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PropertyName::DefaultTextStyle);
    UIWidgetStyle::GetPropertyNames(out, false);
}

void UIListStyle::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    UIPalette::AppendPropertyNames(TUIListStyle, out);
    out.push_back(PropertyName::BackgroundColor);
    out.push_back(PropertyName::BackgroundOpacity);
    out.push_back(PropertyName::CellHeight);
    out.push_back(PropertyName::CellPadding);
    out.push_back(PropertyName::DefaultTextColor);
    out.push_back(PropertyName::DefaultTextStyle);
    out.push_back(PropertyName::GridColor);
    out.push_back(PropertyName::Margin);
    out.push_back(PropertyName::SelectionColorBackground);
    out.push_back(PropertyName::SelectionColorRect);
    out.push_back(PropertyName::SelectionTextColor);
    UIWidgetStyle::GetPropertyNames(out, forCopy);
}

// a few properties return directly; DefaultTextStyle, a failed SelectionTextColor and unknown names continue into UIWidgetStyle::SetProperty
bool UIListStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::CellPadding)
    {
        UIPoint pt(0, 0);
        if (UIUtils::ParsePoint(value, pt))
        {
            SetCellPadding(pt);
            return true;
        }
        return false;
    }
    if (name == PropertyName::CellHeight)
    {
        long height = -1;
        if (UIUtils::ParseLong(value, height))
        {
            SetCellHeight(height);
            return true;
        }
        return false;
    }
    if (name == PropertyName::GridColor)
        return UIUtils::ParseColor(value, mGridColor);
    if (name == PropertyName::DefaultTextStyle)
    {
        mDefaultRendererText->SetParent(this);
        mDefaultRendererText->SetProperty(UIText::PropertyName::Font, value);
        mDefaultRendererText->SetParent(nullptr);
        return UIWidgetStyle::SetProperty(name, value);
    }
    if (name == PropertyName::DefaultTextColor)
        return UIUtils::ParseColor(value, mDefaultTextColor);
    if (name == PropertyName::SelectionColorBackground)
        return UIUtils::ParseColor(value, mSelectionColorBackground);
    if (name == PropertyName::SelectionColorRect)
        return UIUtils::ParseColor(value, mSelectionColorRect);
    if (name == PropertyName::SelectionTextColor)
    {
        UIColor color;
        if (UIUtils::ParseColor(value, color))
        {
            SetSelectionTextColor(color);
            return true;
        }
        return UIWidgetStyle::SetProperty(name, value);
    }
    if (name == PropertyName::Margin)
    {
        UIRect rect(0, 0, 0, 0);
        if (UIUtils::ParseRect(value, rect))
        {
            SetMargin(rect);
            return true;
        }
        return false;
    }
    if (name == PropertyName::BackgroundColor)
    {
        UIColor color;
        if (UIUtils::ParseColor(value, color))
        {
            SetBackgroundColor(color);
            return true;
        }
        return false;
    }
    if (name == PropertyName::BackgroundOpacity)
    {
        float f = 0.0f;
        if (UIUtils::ParseFloat(value, f))
        {
            SetBackgroundOpacity(f);
            return true;
        }
        return false;
    }
    UIPalette::TrySetProperty(*this, name, value);
    return UIWidgetStyle::SetProperty(name, value);
}

bool UIListStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::CellPadding)
        return UIUtils::FormatPoint(value, mCellPadding);
    if (name == PropertyName::CellHeight)
        return UIUtils::FormatLong(value, mCellHeight);
    if (name == PropertyName::GridColor)
        return UIUtils::FormatColor(value, mGridColor);
    if (name == PropertyName::DefaultTextStyle)
    {
        mDefaultRendererText->SetParent(const_cast<UIListStyle *>(this));
        const bool result = mDefaultRendererText->GetProperty(UIText::PropertyName::Font, value);
        mDefaultRendererText->SetParent(nullptr);
        return result;
    }
    if (name == PropertyName::DefaultTextColor)
        return UIUtils::FormatColor(value, mDefaultTextColor);
    if (name == PropertyName::SelectionColorBackground)
        return UIUtils::FormatColor(value, mSelectionColorBackground);
    if (name == PropertyName::SelectionColorRect)
        return UIUtils::FormatColor(value, mSelectionColorRect);
    if (name == PropertyName::SelectionTextColor)
        return UIUtils::FormatColor(value, mSelectionTextColor);
    if (name == PropertyName::Margin)
        return UIUtils::FormatRect(value, mMargin);
    if (name == PropertyName::BackgroundColor)
        return UIUtils::FormatColor(value, mBackgroundColor);
    if (name == PropertyName::BackgroundOpacity)
        return UIUtils::FormatFloat(value, mBackgroundOpacity);
    return UIWidgetStyle::GetProperty(name, value);
}

// the default text and image are linked with the style as their parent so that their path properties resolve
void UIListStyle::Link()
{
    UIBaseObject::Link();
    mDefaultRendererText->SetParent(this);
    mDefaultRendererText->Link();
    mDefaultRendererText->SetParent(nullptr);
    mDefaultRendererImage->SetParent(this);
    mDefaultRendererImage->Link();
    mDefaultRendererImage->SetParent(nullptr);
}

void UIListStyle::SetGridColor(const UIColor &color)
{
    if (mGridColor != color)
    {
        mGridColor = color;
        FireStyleChanged();
    }
}

void UIListStyle::SetCellPadding(const UISize &size)
{
    if (size != mCellPadding)
    {
        mCellPadding = size;
        FireStyleChanged();
    }
}

void UIListStyle::SetCellHeight(long height)
{
    if (height != mCellHeight)
    {
        mCellHeight = height;
        FireStyleChanged();
    }
}

void UIListStyle::SetMargin(const UIRect &rect)
{
    if (rect != mMargin)
    {
        mMargin = rect;
        FireStyleChanged();
    }
}

void UIListStyle::SetBackgroundOpacity(float f)
{
    if (mBackgroundOpacity != f)
    {
        mBackgroundOpacity = f;
        FireStyleChanged();
    }
}

void UIListStyle::SetBackgroundColor(const UIColor &color)
{
    if (mBackgroundColor != color)
    {
        mBackgroundColor = color;
        FireStyleChanged();
    }
}

void UIListStyle::SetSelectionTextColor(const UIColor &color)
{
    if (mSelectionTextColor != color)
    {
        mSelectionTextColor = color;
        FireStyleChanged();
    }
}
