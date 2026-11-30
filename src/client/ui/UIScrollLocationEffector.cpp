// UIScrollLocationEffector.cpp -- see UIScrollLocationEffector.h.
#include "UIScrollLocationEffector.h"

#include "UIClock.h"
#include "UIUtils.h"
#include "UIWidget.h"

const char *const UIScrollLocationEffector::TypeName = "ScrollLocationEffector";

const UILowerString UIScrollLocationEffector::PropertyName::Speed("Speed");
const UILowerString UIScrollLocationEffector::PropertyName::TargetScrollLocation("TargetScrollLocation");

// the effector listens to the UI clock for its whole life (UIClock::gUIClock.Listen)
UIScrollLocationEffector::UIScrollLocationEffector() : mScrollLocationTarget(0, 0), mSpeed(0, 0)
{
    CalculateHeartbeatSkips();
    UIClock::gUIClock().Listen(this);
}

UIScrollLocationEffector::UIScrollLocationEffector(const UIPoint &targetScrollLocation, const UIPoint &speed) : mScrollLocationTarget(targetScrollLocation), mSpeed(speed)
{
    CalculateHeartbeatSkips();
    UIClock::gUIClock().Listen(this);
}

// Deviation: the original reaches the clock through gUIClock (which would create one); with no clock there is nothing to stop listening to.
UIScrollLocationEffector::~UIScrollLocationEffector()
{
    if (UIClock *clock = UIClock::GetSingleton())
        clock->StopListening(this);
}

bool UIScrollLocationEffector::IsA(const UITypeID type) const { return type == TUIScrollLocationEffector || UIEffector::IsA(type); }
const char *UIScrollLocationEffector::GetTypeName() const { return TypeName; }
UIBaseObject *UIScrollLocationEffector::Clone() const { return new UIScrollLocationEffector; }

void UIScrollLocationEffector::SetSpeed(const UIPoint &speed)
{
    mSpeed = speed;
    CalculateHeartbeatSkips();
}

void UIScrollLocationEffector::SetTargetScrollLocation(const UIPoint &target)
{
    mScrollLocationTarget = target;
    CalculateHeartbeatSkips();
}

void UIScrollLocationEffector::CalculateHeartbeatSkips() { mStepper.calculate(mSpeed); }

// the clock heartbeat
void UIScrollLocationEffector::Notify(UINotificationServer *, UIBaseObject *, Code) { mStepper.notify(); }

// Speed, TargetScrollLocation, then the base class's names
void UIScrollLocationEffector::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::Speed);
    in.push_back(PropertyName::TargetScrollLocation);
    UIEffector::GetPropertyNames(in, forCopy);
}

bool UIScrollLocationEffector::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Speed)
    {
        if (!UIUtils::ParsePoint(value, mSpeed))
            return false;
        CalculateHeartbeatSkips();
        return true;
    }
    if (name == PropertyName::TargetScrollLocation)
    {
        if (!UIUtils::ParsePoint(value, mScrollLocationTarget))
            return false;
        CalculateHeartbeatSkips();
        return true;
    }
    return UIEffector::SetProperty(name, value);
}

bool UIScrollLocationEffector::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Speed)
        return UIUtils::FormatPoint(value, mSpeed);
    if (name == PropertyName::TargetScrollLocation)
        return UIUtils::FormatPoint(value, mScrollLocationTarget);
    return UIEffector::GetProperty(name, value);
}

// one heartbeat's worth of pixels towards the target on each axis. Stop when the widget is not a widget or is already at the target, or
// when both axes arrive at this step.
UIEffector::EffectResult UIScrollLocationEffector::Effect(UIBaseObject *theObject)
{
    if (!theObject->IsA(TUIWidget))
        return Stop;
    UIWidget &widget = *static_cast<UIWidget *>(theObject);
    UIPoint current = widget.GetScrollLocation();
    if (current == mScrollLocationTarget)
        return Stop;
    bool keepGoing = UIEffectorStepper::stepAxis(current.x, mScrollLocationTarget.x, mStepper.change.x);
    if (UIEffectorStepper::stepAxis(current.y, mScrollLocationTarget.y, mStepper.change.y))
        keepGoing = true;
    widget.SetScrollLocation(current);
    return keepGoing ? Continue : Stop;
}
