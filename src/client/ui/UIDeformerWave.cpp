// UIDeformerWave.cpp -- see UIDeformerWave.h.
#include "UIDeformerWave.h"

#include "UIClock.h"
#include "UIUtils.h"
#include "UIWidget.h"

#include <cmath>
#include <cstring>

const char *const UIDeformerWave::TypeName = "DeformerWave";

const UILowerString UIDeformerWave::PropertyName::Strength("WaveStrength");
const UILowerString UIDeformerWave::PropertyName::StrengthEnd("WaveStrengthEnd");
const UILowerString UIDeformerWave::PropertyName::Rate("WaveFrequency");
const UILowerString UIDeformerWave::PropertyName::RateEnd("WaveFrequencyEnd");
const UILowerString UIDeformerWave::PropertyName::Duration("WaveDuration");
const UILowerString UIDeformerWave::PropertyName::Interpolate("WaveSingleShot");

namespace
{
    const float kDegreesToRadians = 0.017453292f;
    const float kHeartbeat = 0.016666668f;

    // sin(pi/180 * time * rate) * strength
    float offset(float time, float rate, float strength) { return std::sin(kDegreesToRadians * time * rate) * strength; }

    float lerp(float start, float end, float t) { return (end - start) * t + start; }
}

UIDeformerWave::UIDeformerWave()
    : mStrength(10.0f, 10.0f), mStrengthEnd(0.0f, 0.0f), mRate(15.0f, 15.0f), mRateEnd(0.0f, 0.0f), mDuration(3.0f), mTime(0.0f), mInterpolate(true)
{
}

// leaves the UI clock's listener list
UIDeformerWave::~UIDeformerWave() { UIClock::gUIClock().StopListening(this); }

bool UIDeformerWave::IsA(const UITypeID type) const { return type == TUIDeformerWave || UIDeformer::IsA(type); }
const char *UIDeformerWave::GetTypeName() const { return TypeName; }
UIBaseObject *UIDeformerWave::Clone() const { return new UIDeformerWave; }

// the base names, then the six wave names
void UIDeformerWave::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    UIDeformer::GetPropertyNames(in, forCopy);
    in.push_back(PropertyName::Strength);
    in.push_back(PropertyName::StrengthEnd);
    in.push_back(PropertyName::Rate);
    in.push_back(PropertyName::RateEnd);
    in.push_back(PropertyName::Duration);
    in.push_back(PropertyName::Interpolate);
}

bool UIDeformerWave::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Strength)
        return UIUtils::ParseFloatPoint(value, mStrength);
    if (name == PropertyName::StrengthEnd)
        return UIUtils::ParseFloatPoint(value, mStrengthEnd);
    if (name == PropertyName::Rate)
        return UIUtils::ParseFloatPoint(value, mRate);
    if (name == PropertyName::RateEnd)
        return UIUtils::ParseFloatPoint(value, mRateEnd);
    if (name == PropertyName::Interpolate)
    {
        bool interpolate = true;
        const bool ok = UIUtils::ParseBoolean(value, interpolate);
        if (ok)
            SetInterpolate(interpolate);
        return ok;
    }
    if (name == PropertyName::Duration)
    {
        float duration = 0.0f;
        if (!UIUtils::ParseFloat(value, duration))
            return false;
        SetDuration(duration);
        return true;
    }
    return UIDeformer::SetProperty(name, value);
}

bool UIDeformerWave::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Strength)
        return UIUtils::FormatFloatPoint(value, mStrength);
    if (name == PropertyName::StrengthEnd)
        return UIUtils::FormatFloatPoint(value, mStrengthEnd);
    if (name == PropertyName::Rate)
        return UIUtils::FormatFloatPoint(value, mRate);
    if (name == PropertyName::RateEnd)
        return UIUtils::FormatFloatPoint(value, mRateEnd);
    if (name == PropertyName::Duration)
        return UIUtils::FormatFloat(value, mDuration);
    if (name == PropertyName::Interpolate)
        return UIUtils::FormatBoolean(value, mInterpolate);
    return UIDeformer::GetProperty(name, value);
}

// a single-shot wave that has run its duration releases the target and stops
UIEffector::EffectResult UIDeformerWave::Effect(UIBaseObject *theObject)
{
    UIDeformer::Effect(theObject);
    if (mInterpolate && !(mTime < mDuration))
    {
        SetTarget(nullptr);
        return Stop;
    }
    return Continue;
}

bool UIDeformerWave::Deform(UICanvas &, const UIFloatPoint *points, UIFloatPoint *out, size_t count)
{
    if (mInterpolate)
    {
        if (mDuration > 0.0f && mTime < mDuration)
        {
            const float t = mTime / mDuration;
            const float rateX = lerp(mRate.x, mRateEnd.x, t);
            const float rateY = lerp(mRate.y, mRateEnd.y, t);
            const float strengthX = lerp(mStrength.x, mStrengthEnd.x, t);
            const float strengthY = lerp(mStrength.y, mStrengthEnd.y, t);
            for (size_t i = 0; i < count; ++i, ++out, ++points)
            {
                out->x = offset(points->x + mTime, rateX, strengthX) + points->x;
                out->y = offset(points->y + mTime, rateY, strengthY) + points->y;
            }
        }
        else
            std::memcpy(out, points, sizeof(UIFloatPoint) * count);
    }
    else
    {
        mTime = static_cast<float>(std::fmod(static_cast<double>(mTime), 10000.0));   // the time never gets too big
        for (size_t i = 0; i < count; ++i, ++out, ++points)
        {
            out->x = offset(points->x * mTime, mRate.x, mStrength.x) + points->x;
            out->y = offset(points->y * mTime, mRate.y, mStrength.y) + points->y;
        }
    }
    return mTime < mDuration;
}

// the original keeps the old duration when it is not positive (the test is on the old value) and always restarts the time
void UIDeformerWave::SetDuration(float duration)
{
    const float old = mDuration;
    mTime = 0.0f;
    if (old > 0.0f)
        mDuration = duration;
}

void UIDeformerWave::SetInterpolate(bool interpolate)
{
    if (mInterpolate != interpolate)
    {
        mInterpolate = interpolate;
        mTime = 0.0f;
    }
}

// every UI clock heartbeat advances the time of a deformer that has a target
void UIDeformerWave::Notify(UINotificationServer *server, UIBaseObject *context, UINotification::Code code)
{
    UIDeformer::Notify(server, context, code);
    if (GetTarget())
        mTime += kHeartbeat;
}

void UIDeformerWave::OnTargetChanged(UIWidget *newTarget, UIWidget *oldTarget)
{
    UIDeformer::OnTargetChanged(newTarget, oldTarget);
    if (oldTarget != newTarget)
    {
        mTime = 0.0f;
        if (newTarget)
            UIClock::gUIClock().Listen(this);
        else
            UIClock::gUIClock().StopListening(this);
    }
}
