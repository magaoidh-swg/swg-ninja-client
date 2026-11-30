// UIProgressbarStyle.cpp -- see UIProgressbarStyle.h.
#include "UIProgressbarStyle.h"

#include "UIImageStyle.h"

const char *const UIProgressbarStyle::TypeName = "ProgressbarStyle";                           // string

const UILowerString UIProgressbarStyle::PropertyName::StepSize("StepSize");
const UILowerString UIProgressbarStyle::PropertyName::StartCap("StartCap");
const UILowerString UIProgressbarStyle::PropertyName::Layout("Layout");
const UILowerString UIProgressbarStyle::PropertyName::Inverted("Inverted");
const UILowerString UIProgressbarStyle::PropertyName::EndCap("EndCap");
const UILowerString UIProgressbarStyle::PropertyName::BarStartCap("Bar.StartCap");
const UILowerString UIProgressbarStyle::PropertyName::BarEndCap("Bar.EndCap");
const UILowerString UIProgressbarStyle::PropertyName::BarBackground("Bar.Background");
const UILowerString UIProgressbarStyle::PropertyName::Background("Background");

// all images empty, horizontal, step size 1, not inverted
UIProgressbarStyle::UIProgressbarStyle() : UIWidgetStyle(), mLayout(UIUtils::L_horizontal), mStepSize(1), mInverted(false)
{
    for (int i = 0; i < LastImage; ++i)
        mImages[i] = nullptr;
}

// every image is detached
UIProgressbarStyle::~UIProgressbarStyle()
{
    for (int i = 0; i < LastImage; ++i)
        SetImage(i, nullptr);
}

bool UIProgressbarStyle::IsA(const UITypeID type) const { return type == TUIProgressbarStyle || UIWidgetStyle::IsA(type); }
const char *UIProgressbarStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UIProgressbarStyle::Clone() const { return new UIProgressbarStyle; }

void UIProgressbarStyle::SetImage(int index, UIImageStyle *image)
{
    if (image)
        image->Attach(this);
    if (mImages[index])
        mImages[index]->Detach(this);
    mImages[index] = image;
}

// the order of the comparisons is the order of the enumeration
int UIProgressbarStyle::LookupImageIDByName(const UILowerString &name)
{
    if (name == PropertyName::StartCap)
        return StartCap;
    if (name == PropertyName::Background)
        return Background;
    if (name == PropertyName::EndCap)
        return EndCap;
    if (name == PropertyName::BarStartCap)
        return BarStartCap;
    if (name == PropertyName::BarBackground)
        return BarBackground;
    return name != PropertyName::BarEndCap ? static_cast<int>(LastImage) : static_cast<int>(BarEndCap);
}

void UIProgressbarStyle::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::StartCap);
    in.push_back(PropertyName::Background);
    in.push_back(PropertyName::EndCap);
    in.push_back(PropertyName::BarStartCap);
    in.push_back(PropertyName::BarBackground);
    in.push_back(PropertyName::BarEndCap);
    UIWidgetStyle::GetLinkPropertyNames(in);
}

void UIProgressbarStyle::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::StepSize);
    in.push_back(PropertyName::StartCap);
    in.push_back(PropertyName::Background);
    in.push_back(PropertyName::EndCap);
    in.push_back(PropertyName::BarStartCap);
    in.push_back(PropertyName::BarBackground);
    in.push_back(PropertyName::BarEndCap);
    in.push_back(PropertyName::Layout);
    in.push_back(PropertyName::Inverted);
    UIWidgetStyle::GetPropertyNames(in, forCopy);
}

// an image name takes the path of a UIImageStyle (type 0x2f); an empty value clears it
bool UIProgressbarStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    const int image = LookupImageIDByName(name);
    if (image == LastImage)
    {
        if (name == PropertyName::StepSize)
            return UIUtils::ParseLong(value, mStepSize);
        if (name == PropertyName::Layout)
            return UIUtils::ParseLayout(value, mLayout);
        if (name == PropertyName::Inverted)
            return UIUtils::ParseBoolean(value, mInverted);
    }
    else
    {
        UIBaseObject *const object = GetObjectFromPath(UIUnicode::wideToNarrow(value).c_str(), TUIImageStyle);
        if (object != nullptr || value.empty())
        {
            SetImage(image, static_cast<UIImageStyle *>(object));
            return true;
        }
    }
    return UIWidgetStyle::SetProperty(name, value);
}

bool UIProgressbarStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    const int image = LookupImageIDByName(name);
    if (image != LastImage)
    {
        if (mImages[image])
        {
            GetPathTo(value, mImages[image]);
            return true;
        }
    }
    else
    {
        if (name == PropertyName::StepSize)
            return UIUtils::FormatLong(value, mStepSize);
        if (name == PropertyName::Layout)
            return UIUtils::FormatLayout(value, mLayout);
        if (name == PropertyName::Inverted)
            return UIUtils::FormatBoolean(value, mInverted);
    }
    return UIWidgetStyle::GetProperty(name, value);
}
