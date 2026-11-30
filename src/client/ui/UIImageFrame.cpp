// UIImageFrame.cpp -- see UIImageFrame.h.
#include "UIImageFrame.h"

#include "UIUtils.h"

#include <climits>

const char *const UIImageFrame::TypeName = "ImageFrame";
const UILowerString UIImageFrame::PropertyName::Duration("Duration");

UIImageFrame::UIImageFrame() : mFragments(nullptr), mDuration(1) {}

UIImageFrame::~UIImageFrame()
{
    if (mFragments)
    {
        for (size_t i = 0; i < mFragments->size(); ++i)
            (*mFragments)[i]->Detach(this);
        delete mFragments;
        mFragments = nullptr;
    }
}

bool UIImageFrame::IsA(const UITypeID type) const { return type == TUIImageFrame || UIImageFragment::IsA(type); }
const char *UIImageFrame::GetTypeName() const { return TypeName; }
UIBaseObject *UIImageFrame::Clone() const { return new UIImageFrame; }

void UIImageFrame::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::Duration);
    UIImageFragment::GetPropertyNames(in, forCopy);
}

bool UIImageFrame::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Duration)
    {
        long duration = 0;
        if (!UIUtils::ParseLong(value, duration))
            return false;
        if (duration < 1)
            duration = 1;
        mDuration = static_cast<UITime>(duration);
        return true;
    }
    return UIImageFragment::SetProperty(name, value);
}

bool UIImageFrame::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Duration)
        return UIUtils::FormatLong(value, static_cast<long>(mDuration));
    return UIImageFragment::GetProperty(name, value);
}

// a fragment child is appended, parented and referenced; the frame size becomes the union of the children's source rectangles
bool UIImageFrame::AddChild(UIBaseObject *child)
{
    if (!child || !child->IsA(TUIImageFragment))
        return false;
    if (!mFragments)
        mFragments = new std::vector<UIImageFragment *>;
    mFragments->push_back(static_cast<UIImageFragment *>(child));
    child->SetParent(this);
    child->Attach(this);

    UIRect extent(INT_MAX, INT_MAX, -INT_MAX, -INT_MAX);
    for (size_t i = 0; i < mFragments->size(); ++i)
    {
        const UIImageFragment &f = *(*mFragments)[i];
        const UIRect r = f.GetSourceRect();
        if (r.top < extent.top) extent.top = r.top;
        if (r.left < extent.left) extent.left = r.left;
        if (extent.bottom < r.bottom) extent.bottom = r.bottom;
        if (extent.right < r.right) extent.right = r.right;
    }
    SetSize(extent.right - extent.left, extent.bottom - extent.top);
    return true;
}

bool UIImageFrame::RemoveChild(UIBaseObject *child)
{
    if (!child->IsA(TUIImageFragment) || !mFragments)
        return false;
    for (size_t i = 0; i < mFragments->size(); ++i)
    {
        if ((*mFragments)[i] == child)
        {
            mFragments->erase(mFragments->begin() + static_cast<std::ptrdiff_t>(i));
            child->Detach(this);
            if (mFragments->empty())
            {
                delete mFragments;
                mFragments = nullptr;
            }
            return true;
        }
    }
    return false;
}

void UIImageFrame::GetChildren(UIObjectList &out) const
{
    if (mFragments)
        for (size_t i = 0; i < mFragments->size(); ++i)
            out.push_back((*mFragments)[i]);
}

unsigned long UIImageFrame::GetChildCount() const { return mFragments ? static_cast<unsigned long>(mFragments->size()) : 0; }

void UIImageFrame::Render(UICanvas &destination) const
{
    if (!mFragments)
        UIImageFragment::Render(destination);
    else
        for (size_t i = 0; i < mFragments->size(); ++i)
            (*mFragments)[i]->Render(destination);
}

void UIImageFrame::Render(UICanvas &destination, const UISize &size) const
{
    if (!mFragments)
        UIImageFragment::Render(destination, size);
    else
        for (size_t i = 0; i < mFragments->size(); ++i)
            (*mFragments)[i]->Render(destination, size);
}
