// UIImageStyle.cpp -- see UIImageStyle.h. The animation arithmetic (GetFrame) and the opacity bracketing of Render are transcribed from the machine
// code: the x87 sequences run in 24-bit precision, so every intermediate is a single precision value here.
#include "UIImageStyle.h"

#include "UICanvas.h"
#include "UIImageFragment.h"
#include "UIImageFrame.h"
#include "UIUtils.h"
#include "UIWidget.h"

#include <cmath>

const char *const UIImageStyle::TypeName = "ImageStyle";                                    // string pointer
const UILowerString UIImageStyle::PropertyName::Loop("Loop");
const UILowerString UIImageStyle::PropertyName::Reversing("Reversing");
const UILowerString UIImageStyle::PropertyName::PlayTime("Playtime");
const UILowerString UIImageStyle::PropertyName::OpacityRelativeMin("OpacityRelativeMin");

UIImageStyle::UIImageStyle() : mReversing(false), mLooping(true), mPlayTime(1.0f), mFrames(nullptr), mFragmentSelf(new UIImageFragment), mOpacityRelativeMin(0.0f)
{
    mFragmentSelf->Attach(this);
}

UIImageStyle::~UIImageStyle()
{
    mFragmentSelf->Detach(this);
    mFragmentSelf = nullptr;
    if (mFrames)
    {
        for (std::list<UIImageFrame *>::iterator i = mFrames->begin(); i != mFrames->end(); ++i)
            (*i)->Detach(this);
        delete mFrames;
        mFrames = nullptr;
    }
}

bool UIImageStyle::IsA(const UITypeID type) const { return type == TUIImageStyle || type == TUIStyle || type == TUIObject; }
const char *UIImageStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UIImageStyle::Clone() const { return new UIImageStyle; }

bool UIImageStyle::AddChild(UIBaseObject *child)
{
    if (!child || !child->IsA(TUIImageFrame))
        return false;
    if (!mFrames)
        mFrames = new std::list<UIImageFrame *>;
    mFrames->push_back(static_cast<UIImageFrame *>(child));
    child->SetParent(this);
    child->Attach(this);
    return true;
}

bool UIImageStyle::RemoveChild(UIBaseObject *child)
{
    if (!mFrames)
        return false;
    for (std::list<UIImageFrame *>::iterator i = mFrames->begin(); i != mFrames->end(); ++i)
    {
        if (*i == child)
        {
            mFrames->erase(i);
            child->Detach(this);
            if (mFrames->empty())
            {
                delete mFrames;
                mFrames = nullptr;
            }
            return true;
        }
    }
    return false;
}

UIBaseObject *UIImageStyle::GetChild(const char *name) const
{
    if (mFrames)
        for (std::list<UIImageFrame *>::const_iterator i = mFrames->begin(); i != mFrames->end(); ++i)
            if ((*i)->IsName(name))
                return *i;
    return nullptr;
}

void UIImageStyle::GetChildren(UIObjectList &out) const
{
    if (mFrames)
        for (std::list<UIImageFrame *>::const_iterator i = mFrames->begin(); i != mFrames->end(); ++i)
            out.push_back(*i);
}

unsigned long UIImageStyle::GetChildCount() const { return mFrames ? static_cast<unsigned long>(mFrames->size()) : 0; }

bool UIImageStyle::CanChildMove(UIBaseObject *object, ChildMovementDirection direction)
{
    if (!mFrames || !object)
        return false;
    for (std::list<UIImageFrame *>::const_iterator i = mFrames->begin(); i != mFrames->end(); ++i)
    {
        if (*i == object)
        {
            if (i == mFrames->begin())
            {
                if (direction == Up || direction == Top)
                    return false;
            }
            else
            {
                std::list<UIImageFrame *>::const_iterator next = i;
                if (++next == mFrames->end())
                    if (direction == Down || direction == Bottom)
                        return false;
            }
            return true;
        }
    }
    return false;
}

bool UIImageStyle::MoveChild(UIBaseObject *object, ChildMovementDirection direction)
{
    if (!mFrames || !object)
        return false;
    for (std::list<UIImageFrame *>::iterator i = mFrames->begin(); i != mFrames->end(); ++i)
    {
        if (*i != object)
            continue;
        UIImageFrame *frame = *i;
        switch (direction)
        {
        case Up:
            if (i == mFrames->begin())
                return false;
            {
                std::list<UIImageFrame *>::iterator previous = i;
                --previous;
                mFrames->insert(previous, frame);
                mFrames->erase(i);
            }
            return true;
        case Top:
            if (i == mFrames->begin())
                return false;
            mFrames->push_front(frame);
            mFrames->erase(i);
            return true;
        case Down:
        {
            std::list<UIImageFrame *>::iterator next = i;
            ++next;
            if (next == mFrames->end())
                return false;
            ++next;
            mFrames->insert(next, frame);
            mFrames->erase(i);
            return true;
        }
        case Bottom:
            mFrames->push_back(frame);
            mFrames->erase(i);
            return true;
        }
        return false;
    }
    return false;
}

bool UIImageStyle::GetFrame(UITime time, UIImageFrame *&out) const
{
    if (!mFrames)
        return false;
    const unsigned count = static_cast<unsigned>(mFrames->size());
    if (count < 2)
    {
        if (mFrames->empty())
            return false;
        out = mFrames->front();
        return true;
    }

    float seconds = static_cast<float>(static_cast<double>(time)) * 0.016666668f;   // fild qword; fmul (1/60); stored as float
    if (!(seconds < mPlayTime))
    {
        if (!mReversing && !mLooping)
        {
            out = mFrames->back();
            return true;
        }
        seconds = static_cast<float>(std::fmod(static_cast<double>(seconds), static_cast<double>(mPlayTime)));
    }

    unsigned total = 0;
    for (std::list<UIImageFrame *>::const_iterator i = mFrames->begin(); i != mFrames->end(); ++i)
        total += (*i)->GetDuration();

    unsigned ticks = 0;
    if (mReversing && count > 2)
    {
        const float modifier = static_cast<float>(count - 2) / static_cast<float>(count) + 1.0f;
        const float scaled = (seconds / mPlayTime) * modifier;
        ticks = static_cast<unsigned>(UIFtol(static_cast<double>(scaled * static_cast<float>(total))));
        if (ticks > total)
            ticks = static_cast<unsigned>(UIFtol(static_cast<double>(static_cast<float>(total) * modifier - static_cast<float>(static_cast<int>(ticks)))));
    }
    else if (mLooping)
    {
        ticks = static_cast<unsigned>(UIFtol(static_cast<double>((seconds / mPlayTime) * static_cast<float>(total))));
    }

    unsigned accumulated = 0;
    for (std::list<UIImageFrame *>::const_iterator i = mFrames->begin(); i != mFrames->end(); ++i)
    {
        accumulated += (*i)->GetDuration();
        if (accumulated > ticks)
        {
            out = *i;
            return true;
        }
    }
    return false;
}

namespace
{
    // the translate-with-shear sequence every Render variant uses between PushState and PopState (see UICanvas::Translate)
    void renderAt(UICanvas &canvas, const UIPoint &location, const UIImageFragment &fragment, const UISize *size)
    {
        if (location.x == UIPoint::zero.x && location.y == UIPoint::zero.y)
        {
            if (size)
                fragment.Render(canvas, *size);
            else
                fragment.Render(canvas);
            return;
        }
        canvas.PushState();
        canvas.Translate(location);
        if (size)
            fragment.Render(canvas, *size);
        else
            fragment.Render(canvas);
        canvas.PopState();
    }
}

void UIImageStyle::Render(UIImageFrame &frame, UICanvas &canvas, const UIPoint &location, const UISize &size) const
{
    const float oldOpacity = canvas.GetOpacity();
    canvas.SetOpacity(UIWidget::ComputeRelativeOpacity(oldOpacity, mOpacityRelativeMin));
    renderAt(canvas, location, frame, &size);
    canvas.SetOpacity(oldOpacity);
}

void UIImageStyle::Render(UIImageFrame &frame, UICanvas &canvas, const UIPoint &location) const
{
    const float oldOpacity = canvas.GetOpacity();
    canvas.SetOpacity(UIWidget::ComputeRelativeOpacity(oldOpacity, mOpacityRelativeMin));
    renderAt(canvas, location, frame, nullptr);
    canvas.SetOpacity(oldOpacity);
}

void UIImageStyle::Render(UITime time, UICanvas &canvas, const UIPoint &location, const UISize &size) const
{
    if (!mFrames)
    {
        if (mFragmentSelf && mFragmentSelf->IsReadyToRender())
        {
            const float oldOpacity = canvas.GetOpacity();
            canvas.SetOpacity(UIWidget::ComputeRelativeOpacity(oldOpacity, mOpacityRelativeMin));
            renderAt(canvas, location, *mFragmentSelf, &size);
            canvas.SetOpacity(oldOpacity);
        }
        return;
    }
    UIImageFrame *frame = nullptr;
    if (GetFrame(time, frame) && frame)
        Render(*frame, canvas, location, size);
}

void UIImageStyle::Render(UITime time, UICanvas &canvas, const UIPoint &location) const
{
    if (!mFrames)
    {
        if (mFragmentSelf && mFragmentSelf->IsReadyToRender())
        {
            const float oldOpacity = canvas.GetOpacity();
            canvas.SetOpacity(UIWidget::ComputeRelativeOpacity(oldOpacity, mOpacityRelativeMin));
            renderAt(canvas, location, *mFragmentSelf, nullptr);
            canvas.SetOpacity(oldOpacity);
        }
        return;
    }
    UIImageFrame *frame = nullptr;
    if (GetFrame(time, frame) && frame)
        Render(*frame, canvas, location);
}

const UISize &UIImageStyle::GetSize() const
{
    if (mFragmentSelf && mFragmentSelf->IsReadyToRender())
        return mFragmentSelf->GetSize();
    if (mFrames && !mFrames->empty())
        return mFrames->front()->GetSize();
    return UIPoint::zero;
}

long UIImageStyle::GetWidth() const
{
    if (mFragmentSelf && mFragmentSelf->IsReadyToRender())
        return mFragmentSelf->GetSize().x;
    if (mFrames && !mFrames->empty())
        return mFrames->front()->GetSize().x;
    return 0;
}

long UIImageStyle::GetHeight() const
{
    if (mFragmentSelf && mFragmentSelf->IsReadyToRender())
        return mFragmentSelf->GetSize().y;
    if (mFrames && !mFrames->empty())
        return mFrames->front()->GetSize().y;
    return 0;
}

void UIImageStyle::CopyPropertiesFrom(const UIBaseObject &rhs)
{
    if (rhs.IsA(TUIImageStyle))
    {
        const UIImageStyle &other = static_cast<const UIImageStyle &>(rhs);
        mLooping = other.mLooping;
        mReversing = other.mReversing;
        mPlayTime = other.mPlayTime;
        mOpacityRelativeMin = other.mOpacityRelativeMin;
    }
    UIBaseObject::CopyPropertiesFrom(rhs);
}

void UIImageStyle::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    if (!forCopy)
    {
        in.push_back(PropertyName::Loop);
        in.push_back(PropertyName::Reversing);
        in.push_back(PropertyName::PlayTime);
        in.push_back(PropertyName::OpacityRelativeMin);
    }
    if (mFragmentSelf)
        mFragmentSelf->GetPropertyNames(in, forCopy);
    UIBaseObject::GetPropertyNames(in, forCopy);
}

namespace
{
    bool isFragmentProperty(const UILowerString &n)
    {
        return n == UIImageFragment::PropertyName::Offset || n == UIImageFragment::PropertyName::OffsetProportional ||
               n == UIImageFragment::PropertyName::SourceRect || n == UIImageFragment::PropertyName::SourceResource;
    }
}

bool UIImageStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Loop)
        return UIUtils::ParseBoolean(value, mLooping);
    if (name == PropertyName::Reversing)
        return UIUtils::ParseBoolean(value, mReversing);
    if (name == PropertyName::PlayTime)
        return UIUtils::ParseFloat(value, mPlayTime);
    if (name == PropertyName::OpacityRelativeMin)
        return UIUtils::ParseFloat(value, mOpacityRelativeMin);
    if (isFragmentProperty(name) && mFragmentSelf)
        return mFragmentSelf->SetProperty(name, value);
    return UIBaseObject::SetProperty(name, value);
}

bool UIImageStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Loop)
        return UIUtils::FormatBoolean(value, mLooping);
    if (name == PropertyName::Reversing)
        return UIUtils::FormatBoolean(value, mReversing);
    if (name == PropertyName::PlayTime)
        return UIUtils::FormatFloat(value, mPlayTime);
    if (name == PropertyName::OpacityRelativeMin)
        return UIUtils::FormatFloat(value, mOpacityRelativeMin);
    if (isFragmentProperty(name) && mFragmentSelf)
        return mFragmentSelf->GetProperty(name, value);
    return UIBaseObject::GetProperty(name, value);
}

UICanvas *UIImageStyle::GetSourceCanvas() const
{
    if (mFragmentSelf && mFragmentSelf->IsReadyToRender())
        return mFragmentSelf->GetCanvas();
    if (mFrames && !mFrames->empty() && mFrames->front())
        return mFrames->front()->GetCanvas();
    return nullptr;
}

UIRect UIImageStyle::GetSourceRect() const
{
    if (mFragmentSelf && mFragmentSelf->IsReadyToRender())
        return mFragmentSelf->GetSourceRect();
    if (mFrames && !mFrames->empty() && mFrames->front())
        return mFrames->front()->GetSourceRect();
    return UIRect::zero;
}
