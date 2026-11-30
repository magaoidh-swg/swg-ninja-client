// UIOpacityEffector.cpp -- see UIOpacityEffector.h.
#include "UIOpacityEffector.h"

#include "UIUtils.h"
#include "UIWidget.h"

const char *const UIOpacityEffector::TypeName = "OpacityEffector";

const UILowerString UIOpacityEffector::PropertyName::Speed("Speed");
const UILowerString UIOpacityEffector::PropertyName::TargetOpacity("TargetOpacity");
const UILowerString UIOpacityEffector::PropertyName::TargetOpacity2("TargetOpacity2");
const UILowerString UIOpacityEffector::PropertyName::Background("Background");
const UILowerString UIOpacityEffector::PropertyName::Cycling("Cycling");

namespace
{
    const float kOneSixtieth = 0.016666668f;
}

UIOpacityEffector::UIOpacityEffector() : mBackground(false), mTargetOpacity(0.0f), mTargetOpacity2(0.0f), mOpacitySpeed(0.0f), mOpacityStep(0.0f), mCycling(false) {}

// the step is speed * (1/60) (the single-precision constant)
UIOpacityEffector::UIOpacityEffector(float targetOpacity, float targetOpacity2, float opacitySpeed, bool isCycling)
    : mBackground(false), mTargetOpacity(targetOpacity), mTargetOpacity2(targetOpacity2), mOpacitySpeed(opacitySpeed), mOpacityStep(opacitySpeed * kOneSixtieth), mCycling(isCycling) {}

UIOpacityEffector::~UIOpacityEffector() {}

void UIOpacityEffector::SetOpacitySpeed(float v)
{
    mOpacitySpeed = v;
    mOpacityStep = v * kOneSixtieth;
}

bool UIOpacityEffector::IsA(const UITypeID type) const { return type == TUIOpacityEffector || UIEffector::IsA(type); }
const char *UIOpacityEffector::GetTypeName() const { return TypeName; }
UIBaseObject *UIOpacityEffector::Clone() const { return new UIOpacityEffector; }

// Speed, TargetOpacity, TargetOpacity2, Background, Cycling, then the base class's names
void UIOpacityEffector::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::Speed);
    in.push_back(PropertyName::TargetOpacity);
    in.push_back(PropertyName::TargetOpacity2);
    in.push_back(PropertyName::Background);
    in.push_back(PropertyName::Cycling);
    UIEffector::GetPropertyNames(in, forCopy);
}

bool UIOpacityEffector::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Speed)
    {
        if (!UIUtils::ParseFloat(value, mOpacitySpeed))
            return false;
        mOpacityStep = mOpacitySpeed * kOneSixtieth;
        return true;
    }
    if (name == PropertyName::TargetOpacity)
        return UIUtils::ParseFloat(value, mTargetOpacity);
    if (name == PropertyName::TargetOpacity2)
        return UIUtils::ParseFloat(value, mTargetOpacity2);
    if (name == PropertyName::Background)
        return UIUtils::ParseBoolean(value, mBackground);
    if (name == PropertyName::Cycling)
        return UIUtils::ParseBoolean(value, mCycling);
    return UIEffector::SetProperty(name, value);
}

bool UIOpacityEffector::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Speed)
        return UIUtils::FormatFloat(value, mOpacitySpeed);
    if (name == PropertyName::TargetOpacity)
        return UIUtils::FormatFloat(value, mTargetOpacity);
    if (name == PropertyName::TargetOpacity2)
        return UIUtils::FormatFloat(value, mTargetOpacity2);
    if (name == PropertyName::Background)
        return UIUtils::FormatBoolean(value, mBackground);
    if (name == PropertyName::Cycling)
        return UIUtils::FormatBoolean(value, mCycling);
    return UIEffector::GetProperty(name, value);
}

// one step of mOpacityStep towards the target. Stop (and the target stored exactly) when the next step would reach or pass it.
UIEffector::EffectResult UIOpacityEffector::handleOpacityChange(UIWidget &widget, float targetOpacity) const
{
    EffectResult result = Stop;
    float current = mBackground ? widget.GetBackgroundOpacity() : widget.GetOpacity();
    if (current < targetOpacity)
    {
        current += mOpacityStep;
        if (current > targetOpacity)
            current = targetOpacity;
        else
            result = Continue;
    }
    else if (current >= targetOpacity)
    {
        current -= mOpacityStep;
        if (current < targetOpacity)
            current = targetOpacity;
        else
            result = Continue;
    }
    if (mBackground)
        widget.SetBackgroundOpacity(current);
    else
        widget.SetOpacity(current);
    return result;
}

// cycling effectors remember which half of the cycle they are in with the widget property "UIColorEffectorCycle" ("1" = going to
// TargetOpacity2) and never stop.
UIEffector::EffectResult UIOpacityEffector::Effect(UIBaseObject *theObject)
{
    if (!theObject->IsA(TUIWidget))
        return Stop;
    UIWidget &widget = *static_cast<UIWidget *>(theObject);
    if (!mCycling)
        return handleOpacityChange(widget, mTargetOpacity);

    static const UILowerString cycleProperty("UIColorEffectorCycle");
    UIString value;
    if (!widget.GetProperty(cycleProperty, value))
    {
        if (handleOpacityChange(widget, mTargetOpacity) == Stop)
        {
            value.assign(1, u'1');
            widget.SetProperty(cycleProperty, value);
        }
    }
    else if (handleOpacityChange(widget, mTargetOpacity2) == Stop)
        widget.RemoveProperty(cycleProperty);
    return Continue;
}
