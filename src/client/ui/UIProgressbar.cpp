// UIProgressbar.cpp -- see UIProgressbar.h.
#include "UIProgressbar.h"

#include "UICanvas.h"
#include "UIImageStyle.h"
#include "UIManager.h"
#include "UIProgressbarStyle.h"
#include "UIUtils.h"

const char *const UIProgressbar::TypeName = "Progressbar";                                // string
const UILowerString UIProgressbar::PropertyName::Progress("Progress");
const UILowerString UIProgressbar::PropertyName::Style("Style");

namespace
{
    // the float -> int conversion of the original (_ftol: truncation toward zero)
    int truncate(float v) { return static_cast<int>(v); }

    // the progress rounded up to a multiple of the step size and limited to the range (the same arithmetic in all three layouts).  A step size of 0 divides by zero
    // (a processor exception) in the original; here it is taken as "no rounding"
    int barPosition(int range, float progress, long step)
    {
        int position = truncate(static_cast<float>(range) * progress);
        if (step != 0 && position % step)
            position += static_cast<int>(step) - position % static_cast<int>(step);
        if (position > range)
            position = range;
        return position;
    }
}

UIProgressbar::UIProgressbar() : mStyle(nullptr), mProgress(0.0f) {}

UIProgressbar::~UIProgressbar()
{
    SetStyle(nullptr);
}

bool UIProgressbar::IsA(const UITypeID type) const { return type == TUIProgressbar || type == TUIWidget || type == TUIObject; }
const char *UIProgressbar::GetTypeName() const { return TypeName; }
UIBaseObject *UIProgressbar::Clone() const { return new UIProgressbar; }
UIStyle *UIProgressbar::GetStyle() const { return mStyle; }

void UIProgressbar::SetStyle(UIProgressbarStyle *style)
{
    if (style)
        style->Attach(this);
    if (mStyle)
        mStyle->Detach(this);
    mStyle = style;
}

void UIProgressbar::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::Style);
    UIWidget::GetLinkPropertyNames(in);
}

void UIProgressbar::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::Progress);
    in.push_back(PropertyName::Style);
    UIWidget::GetPropertyNames(in, forCopy);
}

// Progress is parsed straight into the member and clamped to [0, 1] (a value that does not parse fails and leaves it as it was); Style takes the path of
// a UIProgressbarStyle (type 0x33), an empty value clears it
bool UIProgressbar::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Progress)
    {
        if (!UIUtils::ParseFloat(value, mProgress))
            return false;
        if (mProgress < 0.0f)
            mProgress = 0.0f;
        else if (mProgress > 1.0f)
            mProgress = 1.0f;
        return true;
    }
    if (name == PropertyName::Style)
    {
        UIBaseObject *const object = GetObjectFromPath(UIUnicode::wideToNarrow(value).c_str(), TUIProgressbarStyle);
        if (object != nullptr || value.empty())
        {
            SetStyle(static_cast<UIProgressbarStyle *>(object));
            return true;
        }
    }
    return UIWidget::SetProperty(name, value);
}

bool UIProgressbar::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Progress)
        return UIUtils::FormatFloat(value, mProgress);
    if (name == PropertyName::Style && mStyle)
    {
        GetPathTo(value, mStyle);
        return true;
    }
    return UIWidget::GetProperty(name, value);
}

void UIProgressbar::FillHorizontallyAndCap(UICanvas &canvas, long length, UIImageStyle *startCap, UIImageStyle *background, UIImageStyle *endCap) const
{
    const UITime time = UIManager::gUIManager().GetAnimationState();
    canvas.PushState();
    canvas.Clip(0, 0, length, GetSize().y);
    canvas.PushState();
    canvas.Clip(0, 0, length - (endCap ? endCap->GetWidth() : 0), GetSize().y);
    if (startCap)
        canvas.Translate(startCap->GetWidth(), 0);
    if (background)
    {
        const long step = background->GetWidth();
        if (step > 0)
            for (long offset = 0; offset < length; offset += step)
                background->Render(time, canvas, UIPoint(offset, 0));
    }
    canvas.PopState();
    if (startCap)
        startCap->Render(time, canvas, UIPoint::zero);
    if (endCap)
        endCap->Render(time, canvas, UIPoint(length - endCap->GetWidth(), 0));
    canvas.PopState();
}

void UIProgressbar::FillVerticallyAndCap(UICanvas &canvas, long length, UIImageStyle *startCap, UIImageStyle *background, UIImageStyle *endCap) const
{
    const UITime time = UIManager::gUIManager().GetAnimationState();
    canvas.PushState();
    canvas.Clip(0, 0, GetSize().x, length);
    canvas.PushState();
    canvas.Clip(0, 0, GetSize().x, length - (endCap ? endCap->GetHeight() : 0));
    if (startCap)
        canvas.Translate(0, startCap->GetHeight());
    if (background)
    {
        const long step = background->GetHeight();
        if (step > 0)
            for (long offset = 0; offset < length; offset += step)
                background->Render(time, canvas, UIPoint(0, offset));
    }
    canvas.PopState();
    if (startCap)
        startCap->Render(time, canvas, UIPoint::zero);
    if (endCap)
        endCap->Render(time, canvas, UIPoint(0, length - endCap->GetHeight()));
    canvas.PopState();
}

// the background tiles are laid from the far end
void UIProgressbar::FillVerticallyAndCapInverted(UICanvas &canvas, long length, UIImageStyle *startCap, UIImageStyle *background, UIImageStyle *endCap) const
{
    const UITime time = UIManager::gUIManager().GetAnimationState();
    canvas.PushState();
    canvas.Clip(0, 0, GetSize().x, length);
    canvas.PushState();
    canvas.Clip(0, 0, GetSize().x, length - (endCap ? endCap->GetHeight() : 0));
    if (startCap)
        canvas.Translate(0, startCap->GetHeight());
    if (background)
    {
        const long step = background->GetHeight();
        if (step > 0)
            for (long offset = length; offset > 0;)
            {
                offset -= step;
                background->Render(time, canvas, UIPoint(0, offset));
            }
    }
    canvas.PopState();
    if (startCap)
        startCap->Render(time, canvas, UIPoint::zero);
    if (endCap)
        endCap->Render(time, canvas, UIPoint(0, length - endCap->GetHeight()));
    canvas.PopState();
}

// no background fill of its own (no RenderDefault); nothing at all without a style
void UIProgressbar::Render(UICanvas &canvas) const
{
    if (!mStyle)
        return;

    UIImageStyle *const startCap = mStyle->GetImage(UIProgressbarStyle::StartCap);
    UIImageStyle *const background = mStyle->GetImage(UIProgressbarStyle::Background);
    UIImageStyle *const endCap = mStyle->GetImage(UIProgressbarStyle::EndCap);
    const UISize startSize = startCap ? startCap->GetSize() : UISize(0, 0);
    const UISize endSize = endCap ? endCap->GetSize() : UISize(0, 0);

    UIImageStyle *const barStart = mStyle->GetImage(UIProgressbarStyle::BarStartCap);
    UIImageStyle *const barBackground = mStyle->GetImage(UIProgressbarStyle::BarBackground);
    UIImageStyle *const barEnd = mStyle->GetImage(UIProgressbarStyle::BarEndCap);

    switch (mStyle->GetLayout())
    {
    case UIUtils::L_horizontal:
        if (!mStyle->IsInverted())   // inverted horizontal bars draw nothing
        {
            const int range = GetWidth() - (startSize.x + endSize.x);
            const int position = barPosition(range, mProgress, mStyle->GetStepSize());
            FillHorizontallyAndCap(canvas, GetWidth(), startCap, background, endCap);
            FillHorizontallyAndCap(canvas, position + startSize.x + endSize.x, barStart, barBackground, barEnd);
        }
        break;

    case UIUtils::L_vertical:
        if (mStyle->IsInverted())
        {
            const int range = GetHeight() - (startSize.y + endSize.y);
            const int position = barPosition(range, mProgress, mStyle->GetStepSize());
            FillVerticallyAndCap(canvas, GetHeight(), startCap, background, endCap);
            FillVerticallyAndCap(canvas, position + startSize.y + endSize.y, barStart, barBackground, barEnd);
        }
        else
        {
            const int range = GetHeight() - (startSize.y + endSize.y);
            const int position = barPosition(range, mProgress, mStyle->GetStepSize());
            FillVerticallyAndCapInverted(canvas, GetHeight(), startCap, background, endCap);
            canvas.PushState();
            canvas.Translate(0, range - (position + startSize.y + endSize.y));
            FillVerticallyAndCapInverted(canvas, position + startSize.y + endSize.y, barStart, barBackground, barEnd);
            canvas.PopState();
        }
        break;
    }
}
