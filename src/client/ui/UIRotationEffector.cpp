// UIRotationEffector.cpp -- see UIRotationEffector.h.
#include "UIRotationEffector.h"

#include "UIUtils.h"
#include "UIWidget.h"

#include <cmath>

const char *const UIRotationEffector::TypeName = "RotationEffector";

const UILowerString UIRotationEffector::PropertyName::Period("Period");
const UILowerString UIRotationEffector::PropertyName::Cycling("Cycling");
const UILowerString UIRotationEffector::PropertyName::Target("Target");

UIRotationEffector::UIRotationEffector() : mPeriod(1.0f), mStep(0.0f), mCycling(true), mTarget(0.0f) { SetPeriod(1.0f); }

UIRotationEffector::~UIRotationEffector() {}

bool UIRotationEffector::IsA(const UITypeID type) const { return type == TUIRotationEffector || UIEffector::IsA(type); }
const char *UIRotationEffector::GetTypeName() const { return TypeName; }
UIBaseObject *UIRotationEffector::Clone() const { return new UIRotationEffector; }

// a heartbeat is 1/60 s; a zero period does not move (the compare is against 0.0, the factor 60.0)
void UIRotationEffector::SetPeriod(float period)
{
    mPeriod = period;
    if (period == 0.0f)
        mStep = 0.0f;
    else
        mStep = 1.0f / (period * 60.0f);
}

void UIRotationEffector::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::Period);
    in.push_back(PropertyName::Cycling);
    in.push_back(PropertyName::Target);
    UIEffector::GetPropertyNames(in, forCopy);
}

// a Period that parses sets the period and the property is then also handed to the base class (which declines it)
bool UIRotationEffector::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Period)
    {
        float period = 0.0f;
        if (UIUtils::ParseFloat(value, period))
            SetPeriod(period);
        return UIEffector::SetProperty(name, value);
    }
    if (name == PropertyName::Cycling)
        return UIUtils::ParseBoolean(value, mCycling);
    if (name == PropertyName::Target)
        return UIUtils::ParseFloat(value, mTarget);
    return UIEffector::SetProperty(name, value);
}

bool UIRotationEffector::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Period)
        return UIUtils::FormatFloat(value, mPeriod);
    if (name == PropertyName::Cycling)
        return UIUtils::FormatBoolean(value, mCycling);
    if (name == PropertyName::Target)
        return UIUtils::FormatFloat(value, mTarget);
    return UIEffector::GetProperty(name, value);
}

// the fractional part of the widget's rotation advances by mStep. Without Cycling the effector stops (setting exactly Target) when the
// step reaches or passes Target; with Cycling it never stops.
UIEffector::EffectResult UIRotationEffector::Effect(UIBaseObject *theObject)
{
    if (!theObject->IsA(TUIWidget))
        return Stop;
    UIWidget *widget = static_cast<UIWidget *>(theObject);
    double integerPart = 0.0;
    const float current = static_cast<float>(std::modf(static_cast<double>(widget->GetRotation()), &integerPart));
    const float rotation = static_cast<float>(std::modf(static_cast<double>(mStep + current), &integerPart));
    if (!mCycling)
    {
        if (current == mTarget)
        {
            widget->SetRotation(mTarget);
            return Stop;
        }
        if (mStep > 0.0f)
        {
            if ((current < mTarget || current > rotation) && rotation >= mTarget)
            {
                widget->SetRotation(mTarget);
                return Stop;
            }
        }
        else if ((current > mTarget || !(current > rotation)) && rotation <= mTarget)
        {
            widget->SetRotation(mTarget);
            return Stop;
        }
    }
    widget->SetRotation(rotation);
    return Continue;
}
