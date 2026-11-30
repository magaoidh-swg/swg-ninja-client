// UIScrollbar.cpp -- see UIScrollbar.h.
#include "UIScrollbar.h"

#include "UIButton.h"
#include "UISliderbarStyle.h"
#include "UIUtils.h"

#include <algorithm>

const char *const UIScrollbar::TypeName = "Scrollbar";   // string

const UILowerString UIScrollbar::PropertyName::AutoVisibility("AutoVisibility");
const UILowerString UIScrollbar::PropertyName::Control("Control");

UIScrollbar::TabbedPaneScrollSizesFn UIScrollbar::sTabbedPaneScrollSizes = nullptr;

void UIScrollbar::SetTabbedPaneScrollSizesHook(TabbedPaneScrollSizesFn fn) { sTabbedPaneScrollSizes = fn; }

UIScrollbar::UIScrollbar() : mAttachedControl(nullptr), mState(0) {}

UIScrollbar::~UIScrollbar() { AttachToControl(nullptr); }

bool UIScrollbar::IsA(const UITypeID type) const { return type == TUIScrollbar || UISliderbase::IsA(type); }

const char *UIScrollbar::GetTypeName() const { return TypeName; }

UIBaseObject *UIScrollbar::Clone() const { return new UIScrollbar; }

bool UIScrollbar::CanSelect() const { return false; }

void UIScrollbar::AttachToControl(UIWidget *control) { AttachMember(mAttachedControl, control); }

void UIScrollbar::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PropertyName::Control);
    UISliderbase::GetLinkPropertyNames(out);
}

void UIScrollbar::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PropertyName::AutoVisibility);
    out.push_back(PropertyName::Control);
    UISliderbase::GetPropertyNames(out, forCopy);
}

// a control that is one of the scrollbar's own ancestors is refused
bool UIScrollbar::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::AutoVisibility)
    {
        bool b = false;
        if (UIUtils::ParseBoolean(value, b))
        {
            if (b)
                mState |= BF_AutoVisibility;
            else
                mState = static_cast<unsigned char>(mState & ~BF_AutoVisibility);
            return true;
        }
        return false;
    }
    if (name == PropertyName::Control)
    {
        UIBaseObject *const object = GetObjectFromPath(value, TUIWidget);
        if (object != nullptr || value.empty())
        {
            for (const UIBaseObject *parent = GetParent(); parent != nullptr; parent = parent->GetParent())
            {
                if (parent == object)
                    return false;
            }
            AttachToControl(static_cast<UIWidget *>(object));
            return true;
        }
    }
    return UISliderbase::SetProperty(name, value);
}

bool UIScrollbar::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::AutoVisibility)
        return UIUtils::FormatBoolean(value, (mState & BF_AutoVisibility) != 0);
    if (name == PropertyName::Control && mAttachedControl)
    {
        GetPathTo(value, mAttachedControl);
        return true;
    }
    return UISliderbase::GetProperty(name, value);
}

// range * visible / max(visible, extent)
long UIScrollbar::GetDesiredThumbSize(long range) const
{
    if (!mAttachedControl)
        return 0;
    const UISliderbarStyle *const style = GetSliderbarStyle();
    if (!style)
        return 0;

    UISize scrollExtent(0, 0);
    mAttachedControl->GetScrollExtent(scrollExtent);
    long wVisible, wLength;
    if (style->GetLayout() == UIUtils::L_horizontal)
    {
        wVisible = mAttachedControl->GetWidth();
        wLength = scrollExtent.x;
    }
    else
    {
        wVisible = mAttachedControl->GetHeight();
        wLength = scrollExtent.y;
    }
    wLength = std::max(wVisible, wLength);
    if (!wLength)
        return 0;
    return range * wVisible / wLength;
}

long UIScrollbar::GetDesiredThumbPosition(long range) const
{
    if (!mAttachedControl)
        return 0;
    const UISliderbarStyle *const style = GetSliderbarStyle();
    if (!style)
        return 0;

    UISize scrollExtent(0, 0);
    mAttachedControl->GetScrollExtent(scrollExtent);
    long wLength, wPos;
    if (style->GetLayout() == UIUtils::L_horizontal)
    {
        wLength = scrollExtent.x - mAttachedControl->GetWidth();
        wPos = mAttachedControl->GetScrollLocation().x;
    }
    else
    {
        wLength = scrollExtent.y - mAttachedControl->GetHeight();
        wPos = wLength - mAttachedControl->GetScrollLocation().y;
    }
    wLength = std::max(0L, wLength);
    wPos = std::max(0L, wPos);
    wPos = std::min(wLength, wPos);
    if (!wLength)
        return 0;
    return range * wPos / wLength;
}

// vertical scroll bars run opposite to vertical sliders (the start button is at the bottom)
void UIScrollbar::IncrementValue(bool page, bool upDown, bool)
{
    if (!mAttachedControl)
        return;
    const UISliderbarStyle *const style = GetSliderbarStyle();
    if (!style)
        return;

    UISize pageSize(0, 0);
    UISize lineSize(0, 0);
    UIPoint scrollLocation = mAttachedControl->GetScrollLocation();

    if (mAttachedControl->IsA(TUITabbedPane) && sTabbedPaneScrollSizes)
        sTabbedPaneScrollSizes(*mAttachedControl, pageSize, lineSize, upDown, !upDown);
    else
        mAttachedControl->GetScrollSizes(pageSize, lineSize);

    lineSize.x = std::max<long>(1, lineSize.x);
    lineSize.y = std::max<long>(1, lineSize.y);

    if (page)
    {
        if (style->GetLayout() == UIUtils::L_horizontal)
            scrollLocation.x += upDown ? pageSize.x : -pageSize.x;
        else
            scrollLocation.y += upDown ? -pageSize.y : pageSize.y;
    }
    else
    {
        if (style->GetLayout() == UIUtils::L_horizontal)
            scrollLocation.x += upDown ? lineSize.x : -lineSize.x;
        else
            scrollLocation.y += upDown ? -lineSize.y : lineSize.y;
    }
    mAttachedControl->ScrollToPoint(scrollLocation);
}

void UIScrollbar::UpdateValueFromThumbPosition(long position, long range, bool)
{
    if (!mAttachedControl || !range)
        return;
    const UISliderbarStyle *const style = GetSliderbarStyle();
    if (!style)
        return;

    UIPoint pt = mAttachedControl->GetScrollLocation();
    UISize scrollExtent(0, 0);
    mAttachedControl->GetScrollExtent(scrollExtent);
    UISize pageSize(0, 0);
    UISize lineSize(0, 0);
    mAttachedControl->GetScrollSizes(pageSize, lineSize);
    lineSize.x = std::max<long>(1, lineSize.x);
    lineSize.y = std::max<long>(1, lineSize.y);

    if (style->GetLayout() == UIUtils::L_horizontal)
    {
        const long wLength = std::max<long>(0, scrollExtent.x - mAttachedControl->GetWidth());
        pt.x = position * wLength / range;
        pt.x = (pt.x / lineSize.x) * lineSize.x;
    }
    else
    {
        const long wLength = std::max<long>(0, scrollExtent.y - mAttachedControl->GetHeight());
        pt.y = wLength - position * wLength / range;
        pt.y += lineSize.y / 2;
        pt.y = (pt.y / lineSize.y) * lineSize.y;
    }
    mAttachedControl->ScrollToPoint(pt);
}

// the bar is enabled (and the thumb shown) only while the control has something to scroll
void UIScrollbar::UpdatePerFrame()
{
    if (mAttachedControl)
    {
        UISize scrollExtent(0, 0);
        mAttachedControl->GetScrollExtent(scrollExtent);
        const bool enabled = scrollExtent != mAttachedControl->GetSize();
        SetEnabled(enabled);
        if (UIButton *const thumb = GetThumb())
            thumb->SetVisible(enabled);
    }
    else
        SetEnabled(false);
}
