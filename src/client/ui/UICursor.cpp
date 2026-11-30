// UICursor.cpp -- see UICursor.h.
#include "UICursor.h"

#include "UICanvas.h"
#include "UIImageStyle.h"
#include "UIUtils.h"

const char *const UICursor::TypeName = "Cursor";
const UILowerString UICursor::PropertyName::ImageStyle("ImageStyle");
const UILowerString UICursor::PropertyName::HotSpot("HotSpot");

UICursor::UICursor() : mImageStyle(nullptr), mHotSpot(0, 0) {}

UICursor::~UICursor() { SetImageStyle(nullptr); }

bool UICursor::IsA(const UITypeID type) const { return type == TUICursor || type == TUIObject; }
const char *UICursor::GetTypeName() const { return TypeName; }
UIBaseObject *UICursor::Clone() const { return new UICursor; }

void UICursor::Render(UICanvas &canvas, const UIPoint &location) const
{
    if (mImageStyle)
        mImageStyle->Render(0, canvas, location);
}

// the new style is attached before the old one is released
void UICursor::SetImageStyle(UIImageStyle *style)
{
    if (style)
        style->Attach(this);
    if (mImageStyle)
        mImageStyle->Detach(this);
    mImageStyle = style;
}

UISize UICursor::GetSize() const { return mImageStyle ? mImageStyle->GetSize() : UISize(0, 0); }
long UICursor::GetWidth() const { return mImageStyle ? mImageStyle->GetWidth() : 0; }
long UICursor::GetHeight() const { return mImageStyle ? mImageStyle->GetHeight() : 0; }

void UICursor::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::ImageStyle);
    UIBaseObject::GetLinkPropertyNames(in);
}

void UICursor::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::ImageStyle);
    in.push_back(PropertyName::HotSpot);
    UIBaseObject::GetPropertyNames(in, forCopy);
}

bool UICursor::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::ImageStyle)
    {
        UIBaseObject *style = GetObjectFromPath(value, TUIImageStyle);
        if (style || value.empty())
        {
            SetImageStyle(static_cast<UIImageStyle *>(style));
            return true;
        }
    }
    else if (name == PropertyName::HotSpot)
    {
        return UIUtils::ParsePoint(value, mHotSpot);
    }
    return UIBaseObject::SetProperty(name, value);
}

bool UICursor::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::ImageStyle)
    {
        if (mImageStyle)
        {
            GetPathTo(value, mImageStyle);
            return true;
        }
    }
    else if (name == PropertyName::HotSpot)
    {
        return UIUtils::FormatPoint(value, mHotSpot);
    }
    return UIBaseObject::GetProperty(name, value);
}
