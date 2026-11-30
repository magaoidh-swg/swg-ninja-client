// UIImage.cpp -- see UIImage.h.
#include "UIImage.h"

#include "UICanvas.h"
#include "UIClock.h"
#include "UIImageFragment.h"
#include "UIImageFrame.h"
#include "UIImageStyle.h"
#include "UIManager.h"
#include "UIUtils.h"

const char *const UIImage::TypeName = "Image";                                          // string...
const UILowerString UIImage::PropertyName::SourceRect("SourceRect");
const UILowerString UIImage::PropertyName::SourceResource("SourceResource");
const UILowerString UIImage::PropertyName::Stretch("Stretch");
const UILowerString UIImage::PropertyName::Style("Style");

UIImage::UIImage() : mStyle(nullptr), mStretch(true), mSourceRectSet(false), mSourceCanvas(nullptr), mCanvasRectDirty(false)
{
    SetGetsInput(false);   // also clears the "absorbs input" interaction bit 0x40000
}

UIImage::~UIImage()
{
    SetStyle(nullptr);
    SetCanvas(nullptr);
}

bool UIImage::IsA(const UITypeID type) const { return type == TUIImage || type == TUIWidget || type == TUIObject; }
const char *UIImage::GetTypeName() const { return TypeName; }
UIBaseObject *UIImage::Clone() const { return new UIImage; }
UIStyle *UIImage::GetStyle() const { return mStyle; }

void UIImage::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::SourceResource);
    in.push_back(PropertyName::Style);
    UIWidget::GetLinkPropertyNames(in);
}

void UIImage::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::SourceRect);
    in.push_back(PropertyName::SourceResource);
    in.push_back(PropertyName::Stretch);
    in.push_back(PropertyName::Style);
    UIWidget::GetPropertyNames(in, forCopy);
}

void UIImage::SetSourceRect(const UIRect *rect)
{
    if (!rect)
    {
        mSourceRectSet = false;
        return;
    }
    mSourceRectSet = true;
    mSourcePoint.x = rect->left;
    mSourcePoint.y = rect->top;
    mSourceSize.x = rect->right - rect->left;
    mSourceSize.y = rect->bottom - rect->top;
}

bool UIImage::GetSourceRect(UIRect &rect) const
{
    if (!mSourceRectSet)
        return false;
    rect = UIRect(mSourcePoint.x, mSourcePoint.y, mSourcePoint.x + mSourceSize.x, mSourcePoint.y + mSourceSize.y);
    return true;
}

void UIImage::SetStyle(UIImageStyle *style)
{
    RemoveProperty(PropertyName::Style);
    if (style != mStyle)
    {
        if (style)
            style->Attach(this);
        if (mStyle)
            mStyle->Detach(this);
        mStyle = style;
    }
}

void UIImage::SetCanvas(UICanvas *canvas)
{
    if (canvas != mSourceCanvas)
    {
        if (canvas)
            canvas->Attach(this);
        if (mSourceCanvas)
            mSourceCanvas->Detach(this);
        mSourceCanvas = canvas;
        mCanvasRectDirty = true;
    }
}

void UIImage::AutoSetCanvasRect() const
{
    mCanvasRectDirty = false;
    mSourcePoint.x = 0;
    mSourcePoint.y = 0;
    mSourceSize.x = mSourceCanvas->GetWidth();
    mSourceSize.y = mSourceCanvas->GetHeight();
    mSourceRectSet = true;
}

bool UIImage::SetSourceResource(const UIString &name)
{
    if (name.empty())
    {
        RemoveProperty(PropertyName::SourceResource);
        RemoveProperty(PropertyName::SourceRect);
        SetCanvas(nullptr);
        return true;
    }
    UICanvas *canvas = UIManager::gUIManager().GetCanvas(name);
    SetCanvas(canvas);
    return canvas != nullptr;
}

bool UIImage::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::SourceRect)
    {
        UIRect rect;
        if (value.empty())
        {
            mSourceRectSet = false;
            SetCanvas(mSourceCanvas);
            return true;
        }
        if (!UIUtils::ParseRect(value, rect))
            return false;
        mSourcePoint.x = rect.left;
        mSourceSize.y = rect.bottom - rect.top;
        mSourceRectSet = true;
        mSourcePoint.y = rect.top;
        mSourceSize.x = rect.right - rect.left;
        return true;
    }
    if (name == PropertyName::SourceResource)
    {
        if (SetSourceResource(value))
            return true;
    }
    else if (name == PropertyName::Stretch)
    {
        return UIUtils::ParseBoolean(value, mStretch);
    }
    else if (name == PropertyName::Style)
    {
        UIBaseObject *style = GetObjectFromPath(UIUnicode::wideToNarrow(value).c_str(), TUIImageStyle);
        if (style || value.empty())
        {
            SetStyle(static_cast<UIImageStyle *>(style));
            return true;
        }
    }
    return UIWidget::SetProperty(name, value);
}

bool UIImage::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::SourceRect)
    {
        if (!mSourceRectSet)
            value.clear();
        else
            UIUtils::FormatRect(value, UIRect(mSourcePoint.x, mSourcePoint.y, mSourcePoint.x + mSourceSize.x, mSourcePoint.y + mSourceSize.y));
        return true;
    }
    if (name == PropertyName::SourceResource)
    {
        if (mSourceCanvas)
        {
            value = UIUnicode::narrowToWide(mSourceCanvas->GetName());
            return true;
        }
    }
    else if (name == PropertyName::Stretch)
    {
        return UIUtils::FormatBoolean(value, mStretch);
    }
    else if (name == PropertyName::Style)
    {
        if (mStyle)
        {
            UINarrowString path;
            GetPathTo(path, mStyle);
            value = UIUnicode::narrowToWide(path);
            return true;
        }
    }
    return UIWidget::GetProperty(name, value);
}

void UIImage::Render(UICanvas &canvas) const
{
    RenderDefault(canvas);   // background

    if (!mStyle && !mSourceCanvas)
        return;

    const UITime state = UIManager::gUIManager().GetAnimationState();

    const UIImageFragment *fragment = nullptr;
    UIImageFrame *frame = nullptr;
    if (mStyle)
    {
        if (mStyle->GetFrame(state, frame))
            fragment = frame;
        else
            fragment = mStyle->GetFragmentSelf();
        if (fragment && !fragment->IsReadyToRender())
        {
            fragment = nullptr;
            frame = nullptr;
        }
    }

    if (mCanvasRectDirty && !mSourceRectSet && !fragment)
        AutoSetCanvasRect();

    const UISize imageSize = fragment ? fragment->GetSize() : mSourceSize;
    const UISize mySize = GetSize();
    if (mySize.x == 0 || mySize.y == 0 || imageSize.x == 0 || imageSize.y == 0)
        return;

    UIFloatPoint scale(1.0f, 1.0f);
    bool filtered = false;
    if (mStretch && (imageSize.x != mySize.x || imageSize.y != mySize.y))
    {
        if (mySize.x != imageSize.x)
            scale.x = static_cast<float>(imageSize.x) / static_cast<float>(mySize.x);
        if (mySize.y != imageSize.y)
            scale.y = static_cast<float>(imageSize.y) / static_cast<float>(mySize.y);
        filtered = true;
        canvas.EnableFiltering(true);
    }
    canvas.SetSourceScale(scale.x, scale.y);

    if (!mStyle)
    {
        if (mSourceCanvas)
            canvas.BltFrom(mSourceCanvas, mSourcePoint, UIPoint::zero, mySize);
    }
    else if (!frame)
        mStyle->Render(state, canvas, UIPoint::zero, mySize);
    else
        mStyle->Render(*frame, canvas, UIPoint::zero, mySize);

    if (filtered)
    {
        canvas.EnableFiltering(false);
        canvas.SetSourceScale(1.0f, 1.0f);
    }
}
