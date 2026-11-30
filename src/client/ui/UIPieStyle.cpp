// UIPieStyle.cpp -- see UIPieStyle.h.
#include "UIPieStyle.h"

#include "UICanvas.h"
#include "UIImageStyle.h"
#include "UIUtils.h"

#include <cmath>
#include <cstdlib>

const char *const UIPieStyle::TypeName = "PieStyle";   // string pointer

const UILowerString UIPieStyle::PropertyName::ImageStyle("ImageStyle");
const UILowerString UIPieStyle::PropertyName::ImageBottomWidth("ImageBottomWidth");
const UILowerString UIPieStyle::PropertyName::ImageSegmentAngle("ImageSegmentAngle");
const UILowerString UIPieStyle::PropertyName::ImageUvs("ImageUvs");
const UILowerString UIPieStyle::PropertyName::ImageAutoAngle("ImageAutoAngle");

UIPieStyle::UIPieStyle() : UIWidgetStyle(), mImage(nullptr), mSegmentAngle(0.0f), mBottomWidth(0), mAutoAngle(true), mDirty(true)
{
}

UIPieStyle::~UIPieStyle()
{
    SetImageStyle(nullptr);
}

bool UIPieStyle::IsA(const UITypeID type) const { return type == TUIPieStyle || type == TUIWidgetStyle || type == TUIStyle || type == TUIObject; }
const char *UIPieStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UIPieStyle::Clone() const { return new UIPieStyle; }

void UIPieStyle::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::ImageStyle);
    UIWidgetStyle::GetLinkPropertyNames(in);
}

void UIPieStyle::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::ImageStyle);
    in.push_back(PropertyName::ImageBottomWidth);
    in.push_back(PropertyName::ImageSegmentAngle);
    in.push_back(PropertyName::ImageUvs);
    in.push_back(PropertyName::ImageAutoAngle);
    UIWidgetStyle::GetPropertyNames(in, forCopy);
}

bool UIPieStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::ImageStyle)
    {
        UIBaseObject *const object = GetObjectFromPath(UIUnicode::wideToNarrow(value).c_str(), TUIImageStyle);
        if (object || value.empty())
        {
            SetImageStyle(static_cast<UIImageStyle *>(object));
            UIWidgetStyle::SetProperty(name, value);                                // vtable +0x24 (keeps the text of the link)
            return true;
        }
        return UIWidgetStyle::SetProperty(name, value);
    }
    if (name == PropertyName::ImageBottomWidth)
    {
        long width = 0;
        if (!UIUtils::ParseLong(value, width))
            return false;
        SetImageBottomWidth(width);
        return true;
    }
    if (name == PropertyName::ImageSegmentAngle)
    {
        if (mAutoAngle)                                                             // derived from the image, not settable
            return false;
        if (!UIUtils::ParseFloat(value, mSegmentAngle))
            return false;
        mDirty = true;
        return true;
    }
    if (name == PropertyName::ImageUvs)
        return false;
    if (name == PropertyName::ImageAutoAngle)
    {
        if (!UIUtils::ParseBoolean(value, mAutoAngle))
            return false;
        mDirty = true;
        return true;
    }
    return UIWidgetStyle::SetProperty(name, value);
}

// not exported: the readable values
bool UIPieStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::ImageStyle && mImage)
    {
        GetPathTo(value, mImage);
        return true;
    }
    if (name == PropertyName::ImageBottomWidth)
        return UIUtils::FormatLong(value, mBottomWidth);
    if (name == PropertyName::ImageSegmentAngle)
        return UIUtils::FormatFloat(value, mSegmentAngle);
    if (name == PropertyName::ImageAutoAngle)
        return UIUtils::FormatBoolean(value, mAutoAngle);
    if (name == PropertyName::ImageUvs)
    {
        // "u,v;u,v;u,v;u,v": the four corners, "%0.2f,%0.2f" each (FormatFloatPoint)
        value.clear();
        for (int i = 0; i < 4; ++i)
        {
            UIString point;
            UIUtils::FormatFloatPoint(point, mCorners[i]);
            if (i)
                value.push_back(u';');
            value += point;
        }
        return true;
    }
    return UIWidgetStyle::GetProperty(name, value);
}

void UIPieStyle::SetImageStyle(UIImageStyle *image)
{
    if (image == mImage)
        return;
    if (image)
        image->Attach(this);
    if (mImage)
        mImage->Detach(this);
    mImage = image;
    SetImageBottomWidth(mBottomWidth);
    mDirty = true;
}

// limited to 0 .. the image width
void UIPieStyle::SetImageBottomWidth(long width)
{
    if (mImage)
    {
        const long imageWidth = std::labs(mImage->GetWidth());
        long w = width < imageWidth ? width : imageWidth;
        mBottomWidth = w < 1 ? 0 : w;
    }
    else
        mBottomWidth = width;
    mDirty = true;
}

void UIPieStyle::UpdateIfDirty()
{
    if (!mDirty)
        return;
    mDirty = false;
    if (!mImage)
    {
        if (mAutoAngle)
            mSegmentAngle = 0.0f;
        return;
    }
    const float width = static_cast<float>(std::labs(mImage->GetWidth()));
    const long height = std::labs(mImage->GetHeight());
    // the half of what the outer edge is wider than the inner one: the angle of the segment's side
    double half = (static_cast<double>(width) - static_cast<double>(mBottomWidth)) * 0.5;
    if (width == static_cast<float>(mBottomWidth))
        half = static_cast<double>(width) * 0.5;
    if (mAutoAngle)
        mSegmentAngle = static_cast<float>(2.0 * std::atan2(half, static_cast<double>(height)));   // fpatan, doubled

    UICanvas *const canvas = mImage->GetSourceCanvas();
    if (!canvas)
        return;
    const UIRect rect = mImage->GetSourceRect();
    const float inset = static_cast<float>(((rect.right - mBottomWidth) - rect.left) / 2);
    UISize canvasSize(0, 0);
    canvas->GetSize(canvasSize);                                                    // vtable +0x84
    const float cw = static_cast<float>(canvasSize.x);
    const float ch = static_cast<float>(canvasSize.y);
    if (!(cw > 0.0f && ch > 0.0f))
        return;
    const float iw = 1.0f / cw;
    const float ih = 1.0f / ch;
    mCorners[0] = UIFloatPoint(iw * (inset + static_cast<float>(rect.left)), static_cast<float>(rect.bottom) * ih);    // +0x50 / +0x54: inner left
    mCorners[1] = UIFloatPoint(iw * static_cast<float>(rect.left), ih * static_cast<float>(rect.top));                 // +0x58 / +0x5c: outer left
    mCorners[2] = UIFloatPoint(iw * static_cast<float>(rect.right), ih * static_cast<float>(rect.top));                // +0x60 / +0x64: outer right
    mCorners[3] = UIFloatPoint(iw * (static_cast<float>(rect.right) - inset), static_cast<float>(rect.bottom) * ih);   // +0x68 / +0x6c: inner right
}
