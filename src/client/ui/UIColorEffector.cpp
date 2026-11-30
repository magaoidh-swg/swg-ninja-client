// UIColorEffector.cpp -- see UIColorEffector.h.
#include "UIColorEffector.h"

#include "UIButton.h"
#include "UIPalette.h"
#include "UIUtils.h"
#include "UIWidget.h"

const char *const UIColorEffector::TypeName = "ColorEffector";

const UILowerString UIColorEffector::PropertyName::Speed("Speed");
const UILowerString UIColorEffector::PropertyName::TargetColor("TargetColor");
const UILowerString UIColorEffector::PropertyName::TargetColor2("TargetColor2");
const UILowerString UIColorEffector::PropertyName::Cycling("Cycling");
const UILowerString UIColorEffector::PropertyName::Background("Background");
const UILowerString UIColorEffector::PropertyName::BackgroundTint("BackgroundTint");
const UILowerString UIColorEffector::PropertyName::Icon("Icon");
const UILowerString UIColorEffector::PropertyName::RestoreColor("RestoreColor");

// target white, second target black
UIColorEffector::UIColorEffector()
    : mBackground(false), mBackgroundTint(false), mIcon(false), mTargetColor(UIColor::white), mTargetColor2(UIColor::black), mCycling(false), mSpeed(0.0f),
      mStep(0), mOriginalColor(), mRestoreColor(false) {}

// the tint only counts without the background, the icon only without both
UIColorEffector::UIColorEffector(const UIColor &targetColor, float speed, bool background, bool backgroundTint, bool icon)
    : mBackground(background), mBackgroundTint(backgroundTint && !background), mIcon(icon && !background && !backgroundTint), mTargetColor(), mTargetColor2(),
      mCycling(false), mSpeed(0.0f), mStep(0), mOriginalColor(), mRestoreColor(false)
{
    SetTargetColor(targetColor);
    SetSpeed(speed);
}

UIColorEffector::~UIColorEffector() {}

// _ftol(speed * 4.25f) (constant = 255 / 60), the low byte is kept
void UIColorEffector::SetSpeed(float speed)
{
    mSpeed = speed;
    mStep = static_cast<unsigned char>(static_cast<int>(speed * 4.25f));
}

bool UIColorEffector::IsA(const UITypeID type) const { return type == TUIColorEffector || UIEffector::IsA(type); }
const char *UIColorEffector::GetTypeName() const { return TypeName; }
UIBaseObject *UIColorEffector::Clone() const { return new UIColorEffector; }

// the palette property names registered for the type (PalTarget, PalTarget2), Background, Icon, BackgroundTint, Cycling, Speed
// TargetColor, TargetColor2, RestoreColor, then the base class's names
void UIColorEffector::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    UIPalette::AppendPropertyNames(TUIColorEffector, in);
    in.push_back(PropertyName::Background);
    in.push_back(PropertyName::Icon);
    in.push_back(PropertyName::BackgroundTint);
    in.push_back(PropertyName::Cycling);
    in.push_back(PropertyName::Speed);
    in.push_back(PropertyName::TargetColor);
    in.push_back(PropertyName::TargetColor2);
    in.push_back(PropertyName::RestoreColor);
    UIEffector::GetPropertyNames(in, forCopy);
}

bool UIColorEffector::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Speed)
    {
        if (!UIUtils::ParseFloat(value, mSpeed))
            return false;
        SetSpeed(mSpeed);
        return true;
    }
    if (name == PropertyName::TargetColor)
        return UIUtils::ParseColor(value, mTargetColor);
    if (name == PropertyName::TargetColor2)
        return UIUtils::ParseColor(value, mTargetColor2);
    if (name == PropertyName::Cycling)
        return UIUtils::ParseBoolean(value, mCycling);
    if (name == PropertyName::Background)
    {
        if (!UIUtils::ParseBoolean(value, mBackground))
            return false;
        if (mBackground && mBackgroundTint)
            mBackgroundTint = false;
        return true;
    }
    if (name == PropertyName::BackgroundTint)
    {
        if (!UIUtils::ParseBoolean(value, mBackgroundTint))
            return false;
        if (mBackground && mBackgroundTint)
            mBackground = false;
        return true;
    }
    if (name == PropertyName::Icon)
    {
        if (!UIUtils::ParseBoolean(value, mIcon))
            return false;
        if (mIcon)
        {
            mBackgroundTint = false;
            mBackground = false;
        }
        return true;
    }
    if (name == PropertyName::RestoreColor)
        return UIUtils::ParseBoolean(value, mRestoreColor);
    // a Pal* property sets the colour it names, whatever the outcome the base class sees the property too
    UIPalette::TrySetProperty(*this, name, value);
    return UIEffector::SetProperty(name, value);
}

bool UIColorEffector::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Speed)
        return UIUtils::FormatFloat(value, mSpeed);
    if (name == PropertyName::TargetColor)
        return UIUtils::FormatColor(value, mTargetColor);
    if (name == PropertyName::TargetColor2)
        return UIUtils::FormatColor(value, mTargetColor2);
    if (name == PropertyName::Cycling)
        return UIUtils::FormatBoolean(value, mCycling);
    if (name == PropertyName::Background)
        return UIUtils::FormatBoolean(value, mBackground);
    if (name == PropertyName::BackgroundTint)
        return UIUtils::FormatBoolean(value, mBackgroundTint);
    if (name == PropertyName::Icon)
        return UIUtils::FormatBoolean(value, mIcon);
    if (name == PropertyName::RestoreColor)
        return UIUtils::FormatBoolean(value, mRestoreColor);
    return UIEffector::GetProperty(name, value);
}

// the colour this effector drives: background colour, background tint, the button icon colour (zero for a non-button) or the widget colour
UIColor UIColorEffector::GetCurrentColor(const UIWidget *widget) const
{
    if (!widget)
        return UIColor(0, 0, 0, 0);
    if (mBackground)
        return widget->GetBackgroundColor();
    if (mBackgroundTint)
        return widget->GetBackgroundTint();
    if (!mIcon)
        return widget->GetColor();
    if (widget->IsA(TUIButton))
        return static_cast<const UIButton *>(widget)->GetIconColor();
    return UIColor(0, 0, 0, 0);
}

void UIColorEffector::SetCurrentColor(UIWidget *widget, const UIColor &color)
{
    if (!widget)
        return;
    if (mBackground)
        widget->SetBackgroundColor(color);
    else if (mBackgroundTint)
        widget->SetBackgroundTint(color);
    else if (!mIcon)
        widget->SetColor(color, false);
    else if (widget->IsA(TUIButton))
        static_cast<UIButton *>(widget)->SetIconColor(color);
}

// every channel moves by mStep towards the target (clamped to 0..255); Continue while any channel has not arrived. The alpha is kept.
UIEffector::EffectResult UIColorEffector::handleColorChange(UIWidget *widget, const UIColor &targetColor)
{
    EffectResult result = Stop;
    const UIColor currentColor = GetCurrentColor(widget);
    int current[3] = { currentColor.r, currentColor.g, currentColor.b };
    const int target[3] = { targetColor.r, targetColor.g, targetColor.b };
    for (int i = 0; i < 3; ++i)
    {
        if (current[i] < target[i])
        {
            current[i] += mStep;
            if (current[i] > target[i])
                current[i] = target[i];
            else
                result = Continue;
        }
        else if (current[i] > target[i])
        {
            current[i] -= mStep;
            if (current[i] < target[i])
                current[i] = target[i];
            else
                result = Continue;
        }
    }
    UIColor newColor;
    newColor.r = static_cast<unsigned char>(current[0] > 255 ? 255 : (current[0] < 0 ? 0 : current[0]));
    newColor.g = static_cast<unsigned char>(current[1] > 255 ? 255 : (current[1] < 0 ? 0 : current[1]));
    newColor.b = static_cast<unsigned char>(current[2] > 255 ? 255 : (current[2] < 0 ? 0 : current[2]));
    newColor.a = currentColor.a;
    SetCurrentColor(widget, newColor);
    return result;
}

// like the opacity effector, a cycling colour effector flips between the two targets with the "UIColorEffectorCycle" widget property
UIEffector::EffectResult UIColorEffector::Effect(UIBaseObject *theObject)
{
    if (!theObject->IsA(TUIWidget) || mStep == 0)
        return Stop;
    UIWidget *widget = static_cast<UIWidget *>(theObject);
    if (!mCycling)
        return handleColorChange(widget, mTargetColor);

    static const UILowerString cycleProperty("UIColorEffectorCycle");
    UIString value;
    if (!widget->GetProperty(cycleProperty, value))
    {
        if (handleColorChange(widget, mTargetColor) == Stop)
        {
            value.assign(1, u'1');
            widget->SetProperty(cycleProperty, value);
        }
    }
    else if (handleColorChange(widget, mTargetColor2) == Stop)
        widget->RemoveProperty(cycleProperty);
    return Continue;
}

// with RestoreColor the colour the widget has now is remembered
UIEffector::EffectResult UIColorEffector::OnCreate(UIBaseObject *theObject)
{
    if (mRestoreColor)
    {
        const UIWidget *widget = (theObject && theObject->IsA(TUIWidget)) ? static_cast<const UIWidget *>(theObject) : nullptr;
        mOriginalColor = GetCurrentColor(widget);
    }
    return UIEffector::OnCreate(theObject);
}

// With RestoreColor the remembered colour is put back when the effector is cancelled.
void UIColorEffector::OnDestroy(UIBaseObject *theObject)
{
    UIEffector::OnDestroy(theObject);
    if (theObject && mRestoreColor)
        SetCurrentColor(theObject->IsA(TUIWidget) ? static_cast<UIWidget *>(theObject) : nullptr, mOriginalColor);
}
