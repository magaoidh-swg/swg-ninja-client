// UIImageFragment.cpp -- see UIImageFragment.h.
#include "UIImageFragment.h"

#include "UICanvas.h"
#include "UIManager.h"
#include "UIUtils.h"

const char *const UIImageFragment::TypeName = "ImageFragment";
const UILowerString UIImageFragment::PropertyName::Offset("Offset");
const UILowerString UIImageFragment::PropertyName::OffsetProportional("OffsetProportional");
const UILowerString UIImageFragment::PropertyName::SourceRect("SourceRect");
const UILowerString UIImageFragment::PropertyName::SourceResource("Source");

namespace
{
    const int kProportionalDivisor = 100;   // the static initialiser at stores 0x64
}

UIImageFragment::UIImageFragment() : mSourceCanvas(nullptr), mSourceRectSet(false) {}

UIImageFragment::~UIImageFragment() { SetCanvas(nullptr); }

bool UIImageFragment::IsA(const UITypeID type) const { return type == TUIImageFragment || type == TUIObject; }
const char *UIImageFragment::GetTypeName() const { return TypeName; }
UIBaseObject *UIImageFragment::Clone() const { return new UIImageFragment; }

void UIImageFragment::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::SourceResource);
    UIBaseObject::GetLinkPropertyNames(in);
}

void UIImageFragment::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::Offset);
    in.push_back(PropertyName::OffsetProportional);
    in.push_back(PropertyName::SourceRect);
    in.push_back(PropertyName::SourceResource);
    UIBaseObject::GetPropertyNames(in, forCopy);
}

bool UIImageFragment::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Offset)
        return UIUtils::ParsePoint(value, mOffset);
    if (name == PropertyName::OffsetProportional)
        return UIUtils::ParsePoint(value, mOffsetProportional);
    if (name == PropertyName::SourceRect)
    {
        UIRect rect;
        if (!UIUtils::ParseRect(value, rect))
            return false;
        mSourcePoint.x = rect.left;
        mSize.x = rect.right - rect.left;
        mSourceRectSet = true;
        mSourcePoint.y = rect.top;
        mSize.y = rect.bottom - rect.top;
        return true;
    }
    if (name == PropertyName::SourceResource)
    {
        if (SetSourceResource(value))
            return true;
    }
    return UIBaseObject::SetProperty(name, value);
}

bool UIImageFragment::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Offset)
        return UIUtils::FormatPoint(value, mOffset);
    if (name == PropertyName::OffsetProportional)
        return UIUtils::FormatPoint(value, mOffsetProportional);
    if (name == PropertyName::SourceRect)
    {
        if (mSourceRectSet)
            UIUtils::FormatRect(value, UIRect(mSourcePoint.x, mSourcePoint.y, mSourcePoint.x + mSize.x, mSourcePoint.y + mSize.y));
        else
            value.clear();
        return true;
    }
    if (name == PropertyName::SourceResource && mSourceCanvas)
    {
        value = UIUnicode::narrowToWide(mSourceCanvas->GetName());
        return true;
    }
    return UIBaseObject::GetProperty(name, value);
}

// the placement is offset + offsetProportional * size / 100 (integer arithmetic); an unset source rect takes the canvas size first
void UIImageFragment::Render(UICanvas &destination, const UISize &size) const
{
    if (!mSourceRectSet)
        mSourceCanvas->GetSize(const_cast<UIImageFragment *>(this)->mSize);
    const UIPoint pt(mOffset.x + (size.x * mOffsetProportional.x) / kProportionalDivisor,
                     mOffset.y + (mOffsetProportional.y * size.y) / kProportionalDivisor);
    destination.BltFrom(mSourceCanvas, mSourcePoint, pt, size);
}

void UIImageFragment::Render(UICanvas &destination) const
{
    if (!mSourceRectSet)
        mSourceCanvas->GetSize(const_cast<UIImageFragment *>(this)->mSize);
    const UIPoint pt(mOffset.x + (mOffsetProportional.x * mSize.x) / kProportionalDivisor,
                     mOffset.y + (mOffsetProportional.y * mSize.y) / kProportionalDivisor);
    destination.BltFrom(mSourceCanvas, mSourcePoint, pt, mSize);
}

// the original attaches the new canvas before detaching the old one, unconditionally
void UIImageFragment::SetCanvas(UICanvas *canvas)
{
    if (canvas)
        canvas->Attach(this);
    if (mSourceCanvas)
        mSourceCanvas->Detach(this);
    mSourceCanvas = canvas;
}

void UIImageFragment::SetSourceRect(const UIRect &rect)
{
    mSourcePoint.x = rect.left;
    mSourcePoint.y = rect.top;
    mSize.x = rect.right - rect.left;
    mSize.y = rect.bottom - rect.top;
    mSourceRectSet = true;
}

// true only for an empty name (clears the canvas); a resolvable name sets the canvas and still reports false, so SetProperty falls
// through to UIBaseObject and stores the property text
bool UIImageFragment::SetSourceResource(const UIString &name)
{
    UICanvas *canvas = UIManager::gUIManager().GetCanvas(name);
    if (!canvas)
    {
        SetCanvas(nullptr);
        return name.empty();
    }
    SetCanvas(canvas);
    return false;
}
