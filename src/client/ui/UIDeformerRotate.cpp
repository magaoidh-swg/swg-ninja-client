// UIDeformerRotate.cpp -- see UIDeformerRotate.h.
#include "UIDeformerRotate.h"

#include "UIClock.h"
#include "UIUtils.h"
#include "UIWidget.h"

#include <cfloat>
#include <cmath>

const char *const UIDeformerRotate::TypeName = "DeformerRotate";

const UILowerString UIDeformerRotate::PropertyName::HorizontalActive("HorizontalActive");
const UILowerString UIDeformerRotate::PropertyName::HorizontalRight("HorizontalRight");
const UILowerString UIDeformerRotate::PropertyName::VerticalActive("VerticalActive");
const UILowerString UIDeformerRotate::PropertyName::VerticalDown("VerticalDown");
const UILowerString UIDeformerRotate::PropertyName::FromTheCenter("FromTheCenter");
const UILowerString UIDeformerRotate::PropertyName::Duration("DurationInSeconds");
const UILowerString UIDeformerRotate::PropertyName::StartDelay("StartDelayInSeconds");
const UILowerString UIDeformerRotate::PropertyName::SlideIn("SlideIn");
const UILowerString UIDeformerRotate::PropertyName::RotateStart("RotateStartDegrees");
const UILowerString UIDeformerRotate::PropertyName::RotateStop("RotateStopDegrees");
const UILowerString UIDeformerRotate::PropertyName::RotateStopAndHold("RotateStopThenHold");

namespace
{
    const float kPi180 = 3.14f / 180.0f;
    const float kStartRotation = 4.71f;
    const float kUpdateRate = 30.0f / 1000.0f;

    float degreesToRadians(float degrees) { return degrees * kPi180; }

    // start + diff * (3 t^2 - 2 t^3), the sum in the original's order
    float nonLinearInterpolate(float start, float end, float t)
    {
        const float tSquared = t * t;
        const float tCubed = tSquared * t;
        const float diff = end - start;
        return (diff * (tCubed * -2.0f)) + (diff * (tSquared * 3.0f)) + start;
    }
}

UIDeformerRotate::UIDeformerRotate()
    : mHorizontalActive(true), mHorizontalRight(true), mVerticalActive(true), mVerticalDown(true), mFromTheCenter(true), mDuration(0.5f), mTimeSeconds(0.0f),
      mStartDelay(0.0f), mSlideIn(false), mTriggerEffect(false), mRotateStart(0.0f), mRotateStop(360.0f), mRotateStopAndHold(true), mTimerDirty(true),
      mCanvasScale(0.0f, 0.0f)
{
}

UIDeformerRotate::~UIDeformerRotate() {}

bool UIDeformerRotate::IsA(const UITypeID type) const { return type == TUIDeformerRotate || UIDeformer::IsA(type); }
const char *UIDeformerRotate::GetTypeName() const { return TypeName; }
UIBaseObject *UIDeformerRotate::Clone() const { return new UIDeformerRotate; }

void UIDeformerRotate::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    UIDeformer::GetPropertyNames(in, forCopy);
    in.push_back(PropertyName::HorizontalActive);
    in.push_back(PropertyName::HorizontalRight);
    in.push_back(PropertyName::VerticalActive);
    in.push_back(PropertyName::VerticalDown);
    in.push_back(PropertyName::FromTheCenter);
    in.push_back(PropertyName::Duration);
    in.push_back(PropertyName::StartDelay);
    in.push_back(PropertyName::SlideIn);
    in.push_back(PropertyName::RotateStart);
    in.push_back(PropertyName::RotateStop);
    in.push_back(PropertyName::RotateStopAndHold);
}

// each value is parsed into a local (false / 0 initially) and stored only when the parse succeeded
bool UIDeformerRotate::SetProperty(const UILowerString &name, const UIString &value)
{
    bool b = false;
    float f = 0.0f;
    if (name == PropertyName::HorizontalActive)
    {
        if (!UIUtils::ParseBoolean(value, b)) return false;
        mHorizontalActive = b;
        return true;
    }
    if (name == PropertyName::HorizontalRight)
    {
        if (!UIUtils::ParseBoolean(value, b)) return false;
        mHorizontalRight = b;
        return true;
    }
    if (name == PropertyName::VerticalActive)
    {
        if (!UIUtils::ParseBoolean(value, b)) return false;
        mVerticalActive = b;
        return true;
    }
    if (name == PropertyName::VerticalDown)
    {
        if (!UIUtils::ParseBoolean(value, b)) return false;
        mVerticalDown = b;
        return true;
    }
    if (name == PropertyName::FromTheCenter)
    {
        if (!UIUtils::ParseBoolean(value, b)) return false;
        mFromTheCenter = b;
        return true;
    }
    if (name == PropertyName::Duration)
    {
        if (!UIUtils::ParseFloat(value, f)) return false;
        mDuration = f;
        return true;
    }
    if (name == PropertyName::StartDelay)
    {
        if (!UIUtils::ParseFloat(value, f)) return false;
        mStartDelay = f;
        return true;
    }
    if (name == PropertyName::SlideIn)
    {
        if (!UIUtils::ParseBoolean(value, b)) return false;
        mSlideIn = b;
        return true;
    }
    if (name == PropertyName::RotateStart)
    {
        if (!UIUtils::ParseFloat(value, f)) return false;
        mRotateStart = f;
        return true;
    }
    if (name == PropertyName::RotateStop)
    {
        if (!UIUtils::ParseFloat(value, f)) return false;
        mRotateStop = f;
        return true;
    }
    if (name == PropertyName::RotateStopAndHold)
    {
        if (!UIUtils::ParseBoolean(value, b)) return false;
        mRotateStopAndHold = b;
        return true;
    }
    return UIDeformer::SetProperty(name, value);
}

bool UIDeformerRotate::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::HorizontalActive) return UIUtils::FormatBoolean(value, mHorizontalActive);
    if (name == PropertyName::HorizontalRight) return UIUtils::FormatBoolean(value, mHorizontalRight);
    if (name == PropertyName::VerticalActive) return UIUtils::FormatBoolean(value, mVerticalActive);
    if (name == PropertyName::VerticalDown) return UIUtils::FormatBoolean(value, mVerticalDown);
    if (name == PropertyName::FromTheCenter) return UIUtils::FormatBoolean(value, mFromTheCenter);
    if (name == PropertyName::Duration) return UIUtils::FormatFloat(value, mDuration);
    if (name == PropertyName::StartDelay) return UIUtils::FormatFloat(value, mStartDelay);
    if (name == PropertyName::SlideIn) return UIUtils::FormatBoolean(value, mSlideIn);
    if (name == PropertyName::RotateStart) return UIUtils::FormatFloat(value, mRotateStart);
    if (name == PropertyName::RotateStop) return UIUtils::FormatFloat(value, mRotateStop);
    if (name == PropertyName::RotateStopAndHold) return UIUtils::FormatBoolean(value, mRotateStopAndHold);
    return UIDeformer::GetProperty(name, value);
}

bool UIDeformerRotate::Deform(UICanvas &, const UIFloatPoint *pointsIn, UIFloatPoint *pointsOut, size_t count)
{
    UIWidget *const target = GetTarget();

    if (!mTriggerEffect && !(mTimeSeconds < mStartDelay))
    {
        mTriggerEffect = true;
        PlaySoundDelay();
    }

    const bool shouldContinue = !mTriggerEffect;

    if (target && (mRotateStopAndHold || mTimeSeconds < TotalTime()) && mTriggerEffect)
    {
        UIRect worldRect(0, 0, 0, 0);
        target->GetWorldRect(worldRect);
        const long sizeX = worldRect.right - worldRect.left;
        const long sizeY = worldRect.bottom - worldRect.top;
        const float canvasWidth = static_cast<float>(sizeX);
        const float canvasHeight = static_cast<float>(sizeY);

        if (canvasWidth > FLT_MIN && canvasHeight > FLT_MIN)
        {
            UIFloatPoint focus;
            if (mFromTheCenter)
            {
                focus.x = canvasWidth * 0.5f;
                focus.y = canvasHeight * 0.5f;
            }
            else
            {
                focus.y = mVerticalDown ? 0.0f : canvasHeight;
                focus.x = mHorizontalRight ? 0.0f : canvasWidth;
            }
            focus.x += static_cast<float>(worldRect.left);
            focus.y += static_cast<float>(worldRect.top);

            float timeLerp = mTimeSeconds / TotalTime();
            if (timeLerp < 0.0f)
                timeLerp = 0.0f;
            else if (timeLerp > 1.0f)
                timeLerp = 1.0f;

            float rotationRadians = 0.0f;
            if (!mSlideIn)
                rotationRadians = nonLinearInterpolate(degreesToRadians(mRotateStart) + kStartRotation, degreesToRadians(mRotateStop) + kStartRotation, timeLerp);

            for (size_t i = 0; i < count; ++i, ++pointsIn, ++pointsOut)
                updatePoint(timeLerp, rotationRadians, focus, pointsIn, pointsOut);

            if (mTimerDirty)
            {
                mTimerDirty = false;
                const UIFloatPoint minPoint(static_cast<float>(worldRect.left), static_cast<float>(worldRect.top));
                UIFloatPoint rectMin(0.0f, 0.0f);
                updatePoint(timeLerp, rotationRadians, focus, &minPoint, &rectMin);
                const UIFloatPoint maxPoint(static_cast<float>(worldRect.right), static_cast<float>(worldRect.bottom));
                UIFloatPoint rectMax(0.0f, 0.0f);
                updatePoint(timeLerp, rotationRadians, focus, &maxPoint, &rectMax);
                mCanvasScale.x = (rectMax.x - rectMin.x) / canvasWidth;
                mCanvasScale.y = (rectMax.y - rectMin.y) / canvasHeight;
            }
        }
    }
    else
    {
        for (size_t i = 0; i < count; ++i)
            pointsOut[i] = pointsIn[i];
    }
    return shouldContinue;
}

UIEffector::EffectResult UIDeformerRotate::Effect(UIBaseObject *theObject)
{
    UIDeformer::Effect(theObject);
    if (!mRotateStopAndHold && !(TotalTime() > mTimeSeconds))
    {
        SetTarget(nullptr);
        return Stop;
    }
    return Continue;
}

// the UI clock's last frame time (ticks) scaled by 0.03 advances the animation time
void UIDeformerRotate::Notify(UINotificationServer *server, UIBaseObject *context, UINotification::Code code)
{
    UIDeformer::Notify(server, context, code);
    mTimerDirty = true;
    mTimeSeconds += static_cast<float>(UIClock::gUIClock().GetLastFrameTime()) * kUpdateRate;
}

void UIDeformerRotate::OnTargetChanged(UIWidget *newTarget, UIWidget *oldTarget)
{
    UIDeformer::OnTargetChanged(newTarget, oldTarget);
    if (oldTarget != newTarget)
    {
        mTimeSeconds = 0.0f;
        mTriggerEffect = false;
        mTimerDirty = true;
        if (newTarget)
            UIClock::gUIClock().Listen(this);
        else
            UIClock::gUIClock().StopListening(this);
    }
}

void UIDeformerRotate::updatePoint(float timeLerp, float rotationRadians, const UIFloatPoint &focus, const UIFloatPoint *pointIn, UIFloatPoint *pointOut) const
{
    if (mSlideIn)
    {
        if (!(timeLerp < 1.0f))
        {
            *pointOut = *pointIn;
            return;
        }
        pointOut->x = mHorizontalActive ? nonLinearInterpolate(focus.x, pointIn->x, timeLerp) : pointIn->x;
        pointOut->y = mVerticalActive ? nonLinearInterpolate(focus.y, pointIn->y, timeLerp) : pointIn->y;
    }
    else
    {
        const float offsetX = focus.x - pointIn->x;
        const float offsetY = focus.y - pointIn->y;
        const float distance = std::sqrt(offsetY * offsetY + offsetX * offsetX);
        const float angle = rotationRadians - std::atan2(offsetX, offsetY);
        pointOut->x = mHorizontalActive ? std::cos(angle) * distance + focus.x : pointIn->x;
        pointOut->y = mVerticalActive ? std::sin(angle) * distance + focus.y : pointIn->y;
    }
}

UIFloatPoint UIDeformerRotate::GetDeformedScale() const { return mCanvasScale; }
