// UIDropdownboxStyle.cpp -- see UIDropdownboxStyle.h.
#include "UIDropdownboxStyle.h"

#include "UIImageStyle.h"
#include "UIUtils.h"

const char *const UIDropdownboxStyle::TypeName = "DropdownboxStyle";

static_assert(TUIDropdownboxStyle == 0x2d && TUIImageStyle == 0x2f && TUIListboxStyle == 0x31, "ids hard-coded in UIDropdownboxStyle");

// the static UILowerString initialisers: globals
#define UI_DDS_NAME(member, text) const UILowerString UIDropdownboxStyle::PropertyName::member(text)
UI_DDS_NAME(NormalStartCap, "Normal.StartCap");
UI_DDS_NAME(NormalBackground, "Normal.Background");
UI_DDS_NAME(NormalDownArrow, "Normal.DownArrow");
UI_DDS_NAME(DisabledStartCap, "Disabled.StartCap");
UI_DDS_NAME(DisabledBackground, "Disabled.Background");
UI_DDS_NAME(DisabledDownArrow, "Disabled.DownArrow");
UI_DDS_NAME(SelectedStartCap, "Selected.StartCap");
UI_DDS_NAME(SelectedBackground, "Selected.Background");
UI_DDS_NAME(SelectedDownArrow, "Selected.DownArrow");
UI_DDS_NAME(PressedStartCap, "Pressed.StartCap");
UI_DDS_NAME(PressedBackground, "Pressed.Background");
UI_DDS_NAME(PressedDownArrow, "Pressed.DownArrow");
UI_DDS_NAME(DropBy, "DropBy");
UI_DDS_NAME(Padding, "Padding");
UI_DDS_NAME(ListboxStyle, "Listbox.Style");
UI_DDS_NAME(OpenSound, "OpenSound");
UI_DDS_NAME(CloseSound, "CloseSound");
#undef UI_DDS_NAME

typedef UIDropdownboxStyle::PropertyName PN;

namespace
{
    // the table: the image used when the style has none of its own for a state (the Normal image of the same kind)
    const int kImageFallback[UIDropdownboxStyle::LastImage] = { 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2 };
}

UIDropdownboxStyle::UIDropdownboxStyle() : UIWidgetStyle(), mDropBy(100), mPadding(0, 0, 0, 0), mListboxStyle(nullptr)
{
    for (int i = 0; i < LastImage; ++i)
        mImages[i] = nullptr;
}

UIDropdownboxStyle::~UIDropdownboxStyle()
{
    for (int i = 0; i < LastImage; ++i)
        if (mImages[i])
            mImages[i]->Detach(this);
    SetListboxStyle(nullptr);
}

bool UIDropdownboxStyle::IsA(const UITypeID type) const { return type == TUIDropdownboxStyle || UIWidgetStyle::IsA(type); }
const char *UIDropdownboxStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UIDropdownboxStyle::Clone() const { return new UIDropdownboxStyle; }

void UIDropdownboxStyle::SetImage(Image image, UIImageStyle *style)
{
    if (style)
        style->Attach(this);
    if (mImages[image])
        mImages[image]->Detach(this);
    mImages[image] = style;
}

UIImageStyle *UIDropdownboxStyle::GetImage(Image image) const
{
    UIImageStyle *const own = mImages[image];
    return own ? own : mImages[kImageFallback[image]];
}

void UIDropdownboxStyle::SetListboxStyle(UIBaseObject *style)
{
    if (style)
        style->Attach(this);
    if (mListboxStyle)
        mListboxStyle->Detach(this);
    mListboxStyle = style;
}

// the original jumps to the property-name builder: every name of this style is a link candidate
void UIDropdownboxStyle::GetLinkPropertyNames(UIPropertyNameVector &out) const { GetPropertyNames(out, false); }

void UIDropdownboxStyle::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PN::NormalStartCap);
    out.push_back(PN::NormalBackground);
    out.push_back(PN::NormalDownArrow);
    out.push_back(PN::DisabledStartCap);
    out.push_back(PN::DisabledBackground);
    out.push_back(PN::DisabledDownArrow);
    out.push_back(PN::SelectedStartCap);
    out.push_back(PN::SelectedBackground);
    out.push_back(PN::SelectedDownArrow);
    out.push_back(PN::PressedStartCap);
    out.push_back(PN::PressedBackground);
    out.push_back(PN::PressedDownArrow);
    out.push_back(PN::DropBy);
    out.push_back(PN::Padding);
    out.push_back(PN::ListboxStyle);
    out.push_back(PN::OpenSound);
    out.push_back(PN::CloseSound);
    UIWidgetStyle::GetPropertyNames(out, forCopy);
}

bool UIDropdownboxStyle::LookupPropertyImage(const UILowerString &name, Image &image)
{
    if (name == PN::NormalStartCap) image = NormalStartCap;
    else if (name == PN::NormalBackground) image = NormalBackground;
    else if (name == PN::NormalDownArrow) image = NormalDownArrow;
    else if (name == PN::DisabledStartCap) image = DisabledStartCap;
    else if (name == PN::DisabledBackground) image = DisabledBackground;
    else if (name == PN::DisabledDownArrow) image = DisabledDownArrow;
    else if (name == PN::SelectedStartCap) image = SelectedStartCap;
    else if (name == PN::SelectedBackground) image = SelectedBackground;
    else if (name == PN::SelectedDownArrow) image = SelectedDownArrow;
    else if (name == PN::PressedStartCap) image = PressedStartCap;
    else if (name == PN::PressedBackground) image = PressedBackground;
    else if (name == PN::PressedDownArrow) image = PressedDownArrow;
    else return false;
    return true;
}

bool UIDropdownboxStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    Image image = NormalStartCap;
    if (LookupPropertyImage(name, image))
    {
        UIBaseObject *const style = GetObjectFromPath(value, TUIImageStyle);
        if (style || value.empty())
        {
            SetImage(image, static_cast<UIImageStyle *>(style));
            return true;
        }
    }
    else if (name == PN::DropBy)
        return UIUtils::ParseLong(value, mDropBy);
    else if (name == PN::Padding)
        return UIUtils::ParseRect(value, mPadding);
    else if (name == PN::ListboxStyle)
    {
        UIBaseObject *const style = GetObjectFromPath(value, TUIListboxStyle);
        if (style || value.empty())
        {
            SetListboxStyle(style);
            return true;
        }
    }
    return UIWidgetStyle::SetProperty(name, value);
}

bool UIDropdownboxStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    Image image = NormalStartCap;
    if (LookupPropertyImage(name, image))
    {
        if (mImages[image])
        {
            GetPathTo(value, mImages[image]);
            return true;
        }
    }
    else if (name == PN::DropBy)
        return UIUtils::FormatLong(value, mDropBy);
    else if (name == PN::Padding)
        return UIUtils::FormatRect(value, mPadding);
    else if (name == PN::ListboxStyle)
    {
        if (mListboxStyle)
        {
            GetPathTo(value, mListboxStyle);
            return true;
        }
    }
    return UIWidgetStyle::GetProperty(name, value);
}
