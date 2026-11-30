// UITabSetStyle.cpp -- see UITabSetStyle.h.
#include "UITabSetStyle.h"

#include "UIImageStyle.h"

const char *const UITabSetStyle::TypeName = "UITabSetStyle";   // string

static_assert(TUITabSetStyle == 0x39 && TUIWidgetStyle == 0x3e && TUIImageStyle == 0x2f, "ids hard-coded in UITabSetStyle");

// the static UILowerString initialisers: globals in declaration order
#define UI_TSS_NAME(n) const UILowerString UITabSetStyle::PropertyName::n(#n)
UI_TSS_NAME(ActiveTabStartCap);
UI_TSS_NAME(ActiveTabBackground);
UI_TSS_NAME(ActiveTabEndCap);
UI_TSS_NAME(InactiveTabStartCap);
UI_TSS_NAME(InactiveTabBackground);
UI_TSS_NAME(InactiveTabEndCap);
UI_TSS_NAME(BodyTopLeft);
UI_TSS_NAME(BodyTop);
UI_TSS_NAME(BodyTopRight);
UI_TSS_NAME(BodyRight);
UI_TSS_NAME(BodyBottomRight);
UI_TSS_NAME(BodyBottom);
UI_TSS_NAME(BodyBottomLeft);
UI_TSS_NAME(BodyLeft);
UI_TSS_NAME(BodyFill);
UI_TSS_NAME(Layout);
#undef UI_TSS_NAME

typedef UITabSetStyle::PropertyName PN;

UITabSetStyle::UITabSetStyle() : UIWidgetStyle()
{
    for (int i = 0; i < LastImage; ++i)
        mImages[i] = nullptr;
}

UITabSetStyle::~UITabSetStyle()
{
    for (int i = 0; i < LastImage; ++i)
        if (mImages[i])
            mImages[i]->Detach(this);
}

bool UITabSetStyle::IsA(const UITypeID type) const { return type == TUITabSetStyle || UIWidgetStyle::IsA(type); }
const char *UITabSetStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UITabSetStyle::Clone() const { return new UITabSetStyle; }

// the original's slot is `jmp UIWidgetStyle::GetLinkPropertyNames`: the images are not link properties
void UITabSetStyle::GetLinkPropertyNames(UIPropertyNameVector &out) const { UIWidgetStyle::GetLinkPropertyNames(out); }

void UITabSetStyle::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PN::ActiveTabStartCap);
    out.push_back(PN::ActiveTabBackground);
    out.push_back(PN::ActiveTabEndCap);
    out.push_back(PN::InactiveTabStartCap);
    out.push_back(PN::InactiveTabBackground);
    out.push_back(PN::InactiveTabEndCap);
    out.push_back(PN::BodyTopLeft);
    out.push_back(PN::BodyTop);
    out.push_back(PN::BodyTopRight);
    out.push_back(PN::BodyRight);
    out.push_back(PN::BodyBottomRight);
    out.push_back(PN::BodyBottom);
    out.push_back(PN::BodyBottomLeft);
    out.push_back(PN::BodyLeft);
    out.push_back(PN::BodyFill);
    out.push_back(PN::Layout);
    UIWidgetStyle::GetPropertyNames(out, forCopy);
}

bool UITabSetStyle::LookupImageByName(const UILowerString &name, Image &image)
{
    if (name == PN::ActiveTabStartCap) image = ActiveTabStartCap;
    else if (name == PN::ActiveTabBackground) image = ActiveTabBackground;
    else if (name == PN::ActiveTabEndCap) image = ActiveTabEndCap;
    else if (name == PN::InactiveTabStartCap) image = InactiveTabStartCap;
    else if (name == PN::InactiveTabBackground) image = InactiveTabBackground;
    else if (name == PN::InactiveTabEndCap) image = InactiveTabEndCap;
    else if (name == PN::BodyTopLeft) image = BodyTopLeft;
    else if (name == PN::BodyTop) image = BodyTop;
    else if (name == PN::BodyTopRight) image = BodyTopRight;
    else if (name == PN::BodyRight) image = BodyRight;
    else if (name == PN::BodyBottomRight) image = BodyBottomRight;
    else if (name == PN::BodyBottom) image = BodyBottom;
    else if (name == PN::BodyBottomLeft) image = BodyBottomLeft;
    else if (name == PN::BodyLeft) image = BodyLeft;
    else if (name == PN::BodyFill) image = BodyFill;
    else return false;
    return true;
}

// an image name always succeeds (an unresolvable path leaves the image alone); "Layout" is accepted and ignored
bool UITabSetStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    Image image = ActiveTabStartCap;
    if (LookupImageByName(name, image))
    {
        UIImageStyle *const style = static_cast<UIImageStyle *>(GetObjectFromPath(value, TUIImageStyle));
        if (style || value.empty())
            SetImage(image, style);
        return true;
    }
    if (name == PN::Layout)
        return true;
    return UIWidgetStyle::SetProperty(name, value);
}

bool UITabSetStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    Image image = ActiveTabStartCap;
    if (LookupImageByName(name, image))
    {
        if (mImages[image])
        {
            GetPathTo(value, mImages[image]);
            return true;
        }
    }
    else if (name == PN::Layout)
        return true;
    return UIWidgetStyle::GetProperty(name, value);
}

// see the header: the new image is Detached, not Attached, exactly as in the original
void UITabSetStyle::SetImage(Image image, UIImageStyle *style)
{
    if (style == mImages[image])
        return;
    if (style)
        style->Detach(this);
    if (mImages[image])
        mImages[image]->Detach(this);
    mImages[image] = style;
}
