// UITreeViewStyle.cpp -- see UITreeViewStyle.h.
#include "UITreeViewStyle.h"

#include "UIImage.h"
#include "UIImageStyle.h"
#include "UIPalette.h"
#include "UIText.h"
#include "UIUtils.h"

#include <algorithm>

const char *const UITreeViewStyle::TypeName = "TreeViewStyle";

// the static initialisers
const UILowerString UITreeViewStyle::PropertyName::CellHeight("CellHeight");
const UILowerString UITreeViewStyle::PropertyName::CellPadding("CellPadding");
const UILowerString UITreeViewStyle::PropertyName::DefaultTextColor("DefaultTextColor");
const UILowerString UITreeViewStyle::PropertyName::DefaultTextColorHighlight("DefaultTextColorHighlight");
const UILowerString UITreeViewStyle::PropertyName::DefaultTextColorLowlight("DefaultTextColorLowlight");
const UILowerString UITreeViewStyle::PropertyName::DefaultTextStyle("DefaultTextStyle");
const UILowerString UITreeViewStyle::PropertyName::GridColor("GridColor");
const UILowerString UITreeViewStyle::PropertyName::ImageStyleCollapsed("ImageStyleCollapsed");
const UILowerString UITreeViewStyle::PropertyName::ImageStyleExpanded("ImageStyleExpanded");
const UILowerString UITreeViewStyle::PropertyName::Indentation("Indentation");
const UILowerString UITreeViewStyle::PropertyName::SelectionColorBackground("SelectionColorBackground");
const UILowerString UITreeViewStyle::PropertyName::SelectionColorRect("SelectionColorRect");
const UILowerString UITreeViewStyle::PropertyName::SelectionTextColor("SelectionTextColor");
const UILowerString UITreeViewStyle::PropertyName::SelectionTextColorHighlight("SelectionTextColorHighlight");
const UILowerString UITreeViewStyle::PropertyName::SelectionTextColorLowlight("SelectionTextColorLowlight");

UITreeViewStyle::UITreeViewStyle()
    : mGridColor(UIColor::black), mCellHeight(16), mCellPadding(2, 2), mDefaultRendererText(new UIText), mDefaultRendererImage(new UIImage),
      mSelectionColorBackground(0xff, 0xff, 0x88), mSelectionColorRect(0xff, 0x55, 0xcc), mIndentation(16)
{
    mDefaultRendererText->Attach(this);
    mDefaultRendererImage->Attach(this);

    for (int i = 0; i < IST_count; ++i)
        mImageStyles[i] = nullptr;

    for (int i = 0; i < DTC_count; ++i)
    {
        mDefaultTextColors[i] = UIColor::white;
        mSelectionTextColors[i] = UIColor::cyan;
    }
    mDefaultTextColors[DTC_highlight] = UIColor(0xaa, 0xff, 0xff);
    mDefaultTextColors[DTC_lowlight] = UIColor(0xaa, 0xaa, 0xaa);
    mSelectionTextColors[DTC_highlight] = UIColor(0xaa, 0xff, 0xff);
    mSelectionTextColors[DTC_lowlight] = UIColor(0xaa, 0xaa, 0xaa);
}

UITreeViewStyle::~UITreeViewStyle()
{
    mDefaultRendererText->Detach(this);
    mDefaultRendererImage->Detach(this);
    for (int i = 0; i < IST_count; ++i)
        SetImageStyle(static_cast<ImageStyleType>(i), nullptr);
}

bool UITreeViewStyle::IsA(const UITypeID type) const { return type == TUITreeViewStyle || UIWidgetStyle::IsA(type); }

const char *UITreeViewStyle::GetTypeName() const { return TypeName; }

UIBaseObject *UITreeViewStyle::Clone() const { return new UITreeViewStyle; }

void UITreeViewStyle::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PropertyName::DefaultTextStyle);
    out.push_back(PropertyName::ImageStyleCollapsed);
    out.push_back(PropertyName::ImageStyleExpanded);
    UIWidgetStyle::GetLinkPropertyNames(out);
}

void UITreeViewStyle::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    UIPalette::AppendPropertyNames(TUITreeViewStyle, out);
    out.push_back(PropertyName::CellPadding);
    out.push_back(PropertyName::CellHeight);
    out.push_back(PropertyName::GridColor);
    out.push_back(PropertyName::DefaultTextStyle);
    out.push_back(PropertyName::DefaultTextColor);
    out.push_back(PropertyName::DefaultTextColorHighlight);
    out.push_back(PropertyName::DefaultTextColorLowlight);
    out.push_back(PropertyName::SelectionTextColor);
    out.push_back(PropertyName::SelectionTextColorHighlight);
    out.push_back(PropertyName::SelectionTextColorLowlight);
    out.push_back(PropertyName::SelectionColorBackground);
    out.push_back(PropertyName::SelectionColorRect);
    out.push_back(PropertyName::ImageStyleCollapsed);
    out.push_back(PropertyName::ImageStyleExpanded);
    out.push_back(PropertyName::Indentation);
    UIWidgetStyle::GetPropertyNames(out, forCopy);
}

// the colour / number properties return directly; a failed image style path, DefaultTextStyle and the unknown names (after the palette) continue into
// UIWidgetStyle::SetProperty
bool UITreeViewStyle::SetProperty(const UILowerString &name, const UIString &value)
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
        return UIUtils::ParseColor(value, mDefaultTextColors[DTC_normal]);
    if (name == PropertyName::DefaultTextColorHighlight)
        return UIUtils::ParseColor(value, mDefaultTextColors[DTC_highlight]);
    if (name == PropertyName::DefaultTextColorLowlight)
        return UIUtils::ParseColor(value, mDefaultTextColors[DTC_lowlight]);
    if (name == PropertyName::SelectionTextColor)
        return UIUtils::ParseColor(value, mSelectionTextColors[DTC_normal]);
    if (name == PropertyName::SelectionTextColorHighlight)
        return UIUtils::ParseColor(value, mSelectionTextColors[DTC_highlight]);
    if (name == PropertyName::SelectionTextColorLowlight)
        return UIUtils::ParseColor(value, mSelectionTextColors[DTC_lowlight]);
    if (name == PropertyName::SelectionColorBackground)
        return UIUtils::ParseColor(value, mSelectionColorBackground);
    if (name == PropertyName::SelectionColorRect)
        return UIUtils::ParseColor(value, mSelectionColorRect);
    if (name == PropertyName::Indentation)
        return UIUtils::ParseLong(value, mIndentation);
    if (name == PropertyName::ImageStyleCollapsed)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIImageStyle);
        if (object != nullptr || value.empty())
        {
            SetImageStyle(IST_collapsed, static_cast<UIImageStyle *>(object));
            return true;
        }
    }
    else if (name == PropertyName::ImageStyleExpanded)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIImageStyle);
        if (object != nullptr || value.empty())
        {
            SetImageStyle(IST_expanded, static_cast<UIImageStyle *>(object));
            return true;
        }
    }
    else
        UIPalette::TrySetProperty(*this, name, value);
    return UIWidgetStyle::SetProperty(name, value);
}

bool UITreeViewStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::CellPadding)
        return UIUtils::FormatPoint(value, mCellPadding);
    if (name == PropertyName::CellHeight)
        return UIUtils::FormatLong(value, mCellHeight);
    if (name == PropertyName::GridColor)
        return UIUtils::FormatColor(value, mGridColor);
    if (name == PropertyName::DefaultTextStyle)
    {
        mDefaultRendererText->SetParent(const_cast<UITreeViewStyle *>(this));
        const bool result = mDefaultRendererText->GetProperty(UIText::PropertyName::Font, value);
        mDefaultRendererText->SetParent(nullptr);
        return result;
    }
    if (name == PropertyName::DefaultTextColor)
        return UIUtils::FormatColor(value, mDefaultTextColors[DTC_normal]);
    if (name == PropertyName::DefaultTextColorHighlight)
        return UIUtils::FormatColor(value, mDefaultTextColors[DTC_highlight]);
    if (name == PropertyName::DefaultTextColorLowlight)
        return UIUtils::FormatColor(value, mDefaultTextColors[DTC_lowlight]);
    if (name == PropertyName::SelectionTextColor)
        return UIUtils::FormatColor(value, mSelectionTextColors[DTC_normal]);
    if (name == PropertyName::SelectionTextColorHighlight)
        return UIUtils::FormatColor(value, mSelectionTextColors[DTC_highlight]);
    if (name == PropertyName::SelectionTextColorLowlight)
        return UIUtils::FormatColor(value, mSelectionTextColors[DTC_lowlight]);
    if (name == PropertyName::SelectionColorBackground)
        return UIUtils::FormatColor(value, mSelectionColorBackground);
    if (name == PropertyName::SelectionColorRect)
        return UIUtils::FormatColor(value, mSelectionColorRect);
    if (name == PropertyName::Indentation)
        return UIUtils::FormatLong(value, mIndentation);
    if (name == PropertyName::ImageStyleCollapsed)
    {
        if (mImageStyles[IST_collapsed])
        {
            GetPathTo(value, mImageStyles[IST_collapsed]);
            return true;
        }
    }
    else if (name == PropertyName::ImageStyleExpanded)
    {
        if (mImageStyles[IST_expanded])
        {
            GetPathTo(value, mImageStyles[IST_expanded]);
            return true;
        }
    }
    return UIWidgetStyle::GetProperty(name, value);
}

// the default text and image are linked with the style as their parent so that their path properties resolve; the image styles are linked too
void UITreeViewStyle::Link()
{
    UIBaseObject::Link();
    mDefaultRendererText->SetParent(this);
    mDefaultRendererText->Link();
    mDefaultRendererText->SetParent(nullptr);
    mDefaultRendererImage->SetParent(this);
    mDefaultRendererImage->Link();
    mDefaultRendererImage->SetParent(nullptr);
    for (int i = 0; i < IST_count; ++i)
        if (mImageStyles[i])
            mImageStyles[i]->Link();
}

void UITreeViewStyle::SetCellPadding(const UISize &size) { mCellPadding = size; }
void UITreeViewStyle::SetCellHeight(long height) { mCellHeight = height; }

void UITreeViewStyle::SetImageStyle(ImageStyleType type, UIImageStyle *style)
{
    UIImageStyle *&slot = mImageStyles[type];
    if (style != slot)
    {
        if (style)
            style->Attach(this);
        if (slot)
            slot->Detach(this);
        slot = style;
    }
}

UIImageStyle *UITreeViewStyle::GetImageStyle(ImageStyleType type) const { return mImageStyles[type]; }

UIImage &UITreeViewStyle::GetDefaultImage(ImageStyleType type) { return GetDefaultImage(GetImageStyle(type)); }

// the default image shows the style, square, at the smaller of the indentation and the cell height (the cell height when the indentation is 0), centred in the
// indentation x cell height box
UIImage &UITreeViewStyle::GetDefaultImage(UIImageStyle *style)
{
    mDefaultRendererImage->SetStyle(style);
    const long size = mIndentation == 0 ? mCellHeight : std::min(mIndentation, mCellHeight);
    mDefaultRendererImage->SetSize(UISize(size, size));
    mDefaultRendererImage->SetLocation((mIndentation - size) / 2, (mCellHeight - size) / 2, false);
    return *mDefaultRendererImage;
}

UIText &UITreeViewStyle::GetDefaultText(DefaultTextColors index, bool selected)
{
    mDefaultRendererText->SetTextColor(GetDefaultTextColor(index, selected));
    return *mDefaultRendererText;
}

// a selected row takes the first array: sic
const UIColor &UITreeViewStyle::GetDefaultTextColor(DefaultTextColors index, bool selected) const
{
    return selected ? mDefaultTextColors[index] : mSelectionTextColors[index];
}
