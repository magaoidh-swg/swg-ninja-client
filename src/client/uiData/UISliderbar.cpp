// UISliderbar.cpp -- see UISliderbar.h.
#include "UISliderbar.h"

#include "UIEventCallback.h"
#include "UIUtils.h"

#include <algorithm>

const char *const UISliderbar::TypeName = "Sliderbar";   // string

const UILowerString UISliderbar::PropertyName::Value("Value");
const UILowerString UISliderbar::PropertyName::UpperLimitAllowedEnabled("UpperLimitAllowedEnabled");
const UILowerString UISliderbar::PropertyName::UpperLimitAllowed("UpperLimitAllowed");
const UILowerString UISliderbar::PropertyName::UpperLimit("UpperLimit");
const UILowerString UISliderbar::PropertyName::LowerLimit("LowerLimit");

UISliderbar::UISliderbar() : mLowerLimit(0), mUpperLimit(0), mUpperLimitAllowed(0), mValue(0), mUpperLimitAllowedEnabled(false) {}

UISliderbar::~UISliderbar() {}

bool UISliderbar::IsA(const UITypeID type) const { return type == TUISliderbar || UISliderbase::IsA(type); }

const char *UISliderbar::GetTypeName() const { return TypeName; }

UIBaseObject *UISliderbar::Clone() const { return new UISliderbar; }

// clamps to [lower, upper] (and to the allowed upper limit when enabled); a change tells the listeners (OnSliderbarChanged / "OnSliderChange")
void UISliderbar::SetValue(long value, bool notify)
{
    value = std::max(mLowerLimit, value);
    if (mUpperLimitAllowedEnabled)
        value = std::min(value, mUpperLimitAllowed);
    value = std::min(value, mUpperLimit);
    if (mValue != value)
    {
        mValue = value;
        if (notify)
            SendCallback(&UIEventCallback::OnSliderbarChanged, UISliderbase::PropertyName::OnSliderChange);
    }
}

void UISliderbar::SetUpperLimitAllowed(long value, bool notify)
{
    value = std::max(mLowerLimit, value);
    mUpperLimitAllowed = std::min(value, mUpperLimit);
    if (mUpperLimitAllowedEnabled)
        SetValue(std::min(mValue, mUpperLimitAllowed), notify);
}

void UISliderbar::SetUpperLimit(long value, bool notify)
{
    mUpperLimit = std::max(mLowerLimit, value);
    SetValue(mValue, notify);
}

// a lower limit above the upper limit drags the upper limit along
void UISliderbar::SetLowerLimit(long value, bool notify)
{
    if (mUpperLimit < value)
        mUpperLimit = value;
    mLowerLimit = value;
    SetValue(mValue, notify);
}

void UISliderbar::SetUpperLimitAllowedEnabled(bool b)
{
    mUpperLimitAllowedEnabled = b;
    if (b)
        SetUpperLimitAllowed(mUpperLimitAllowed, true);
}

void UISliderbar::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PropertyName::LowerLimit);
    out.push_back(PropertyName::UpperLimit);
    out.push_back(PropertyName::UpperLimitAllowed);
    out.push_back(PropertyName::UpperLimitAllowedEnabled);
    out.push_back(PropertyName::Value);
    UISliderbase::GetPropertyNames(out, forCopy);
}

bool UISliderbar::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Value)
    {
        long v;
        if (UIUtils::ParseLong(value, v))
        {
            SetValue(v, true);
            return true;
        }
        return false;
    }
    if (name == PropertyName::LowerLimit)
    {
        long v = 0;
        if (UIUtils::ParseLong(value, v))
        {
            SetLowerLimit(v, true);
            return true;
        }
        return false;
    }
    if (name == PropertyName::UpperLimit)
    {
        long v = 0;
        if (UIUtils::ParseLong(value, v))
        {
            SetUpperLimit(v, true);
            return true;
        }
        return false;
    }
    if (name == PropertyName::UpperLimitAllowed)
    {
        long v = 0;
        if (UIUtils::ParseLong(value, v))
        {
            SetUpperLimitAllowed(v, true);
            return true;
        }
        return false;
    }
    if (name == PropertyName::UpperLimitAllowedEnabled)
    {
        bool b = false;
        if (UIUtils::ParseBoolean(value, b))
        {
            SetUpperLimitAllowedEnabled(b);
            return true;
        }
        return false;
    }
    return UISliderbase::SetProperty(name, value);
}

bool UISliderbar::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Value)
        return UIUtils::FormatLong(value, mValue);
    if (name == PropertyName::LowerLimit)
        return UIUtils::FormatLong(value, mLowerLimit);
    if (name == PropertyName::UpperLimit)
        return UIUtils::FormatLong(value, mUpperLimit);
    if (name == PropertyName::UpperLimitAllowed)
        return UIUtils::FormatLong(value, mUpperLimitAllowed);
    if (name == PropertyName::UpperLimitAllowedEnabled)
        return UIUtils::FormatBoolean(value, mUpperLimitAllowedEnabled);
    return UISliderbase::GetProperty(name, value);
}

long UISliderbar::GetDesiredThumbSize(long) const { return 0; }

// x87 at 24 bit precision: fild span; fcom 0; fild (value - lower); fdiv; fild range; fmul; _ftol
long UISliderbar::GetDesiredThumbPosition(long range) const
{
    if (range < 0)
        return 0;
    const long span = mUpperLimit - mLowerLimit;
    if (!(static_cast<double>(span) > 0.0))
        return 0;
    const float quotient = static_cast<float>(static_cast<double>(mValue - mLowerLimit) / static_cast<double>(span));
    const float scaled = static_cast<float>(static_cast<double>(quotient) * static_cast<double>(range));
    return UIFtol(scaled);
}

void UISliderbar::IncrementValue(bool, bool upDown, bool notify)
{
    SetValue(upDown ? mValue + 1 : mValue - 1, notify);
}

void UISliderbar::UpdateValueFromThumbPosition(long position, long range, bool notify)
{
    if (position >= 0 && range > 0)
    {
        if (position >= range)
        {
            SetValue(mUpperLimit, notify);
            return;
        }
        // fild (upper - lower + 1); fild position; fild range; fdivp; fmulp; _ftol
        const float quotient = static_cast<float>(static_cast<double>(position) / static_cast<double>(range));
        const float scaled = static_cast<float>(static_cast<double>(mUpperLimit - mLowerLimit + 1) * static_cast<double>(quotient));
        SetValue(UIFtol(scaled) + mLowerLimit, notify);
        return;
    }
    SetValue(mLowerLimit, notify);
}

bool UISliderbar::GetDesiredDisabledTrackPosition(long range, long &pos) const
{
    if (!mUpperLimitAllowedEnabled)
        return false;
    if (mUpperLimitAllowed <= mLowerLimit || mUpperLimitAllowed >= mUpperLimit)
        return false;
    const long span = mUpperLimit - mLowerLimit;
    if (!(static_cast<double>(span) > 0.0))
        return false;
    const float quotient = static_cast<float>(static_cast<double>(mUpperLimitAllowed - mLowerLimit) / static_cast<double>(span));
    const float scaled = static_cast<float>(static_cast<double>(quotient) * static_cast<double>(range));
    pos = UIFtol(scaled);
    return true;
}
