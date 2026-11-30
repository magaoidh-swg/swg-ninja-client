// UILocationEffector.cpp -- see UILocationEffector.h.
#include "UILocationEffector.h"

#include "UIClock.h"
#include "UIUtils.h"
#include "UIWidget.h"

const char *const UILocationEffector::TypeName = "LocationEffector";

const UILowerString UILocationEffector::PropertyName::Speed("Speed");
const UILowerString UILocationEffector::PropertyName::TargetLocation("TargetLocation");

// the effector listens to the UI clock for its whole life (UIClock::gUIClock.Listen)
UILocationEffector::UILocationEffector() : mLocationTarget(0, 0), mSpeed(0, 0)
{
    CalculateHeartbeatSkips();
    UIClock::gUIClock().Listen(this);
}

UILocationEffector::UILocationEffector(const UIPoint &targetLocation, const UIPoint &speed) : mLocationTarget(targetLocation), mSpeed(speed)
{
    CalculateHeartbeatSkips();
    UIClock::gUIClock().Listen(this);
}

// Deviation: the original reaches the clock through gUIClock (which would create one); with no clock there is nothing to stop listening to.
UILocationEffector::~UILocationEffector()
{
    if (UIClock *clock = UIClock::GetSingleton())
        clock->StopListening(this);
}

bool UILocationEffector::IsA(const UITypeID type) const { return type == TUILocationEffector || UIEffector::IsA(type); }
const char *UILocationEffector::GetTypeName() const { return TypeName; }
UIBaseObject *UILocationEffector::Clone() const { return new UILocationEffector; }

void UILocationEffector::SetSpeed(const UIPoint &speed)
{
    mSpeed = speed;
    CalculateHeartbeatSkips();
}

void UILocationEffector::SetTargetLocation(const UIPoint &target)
{
    mLocationTarget = target;
    CalculateHeartbeatSkips();
}

void UILocationEffector::CalculateHeartbeatSkips() { mStepper.calculate(mSpeed); }

// the clock heartbeat
void UILocationEffector::Notify(UINotificationServer *, UIBaseObject *, Code) { mStepper.notify(); }

// Speed, TargetLocation, then the base class's names
void UILocationEffector::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::Speed);
    in.push_back(PropertyName::TargetLocation);
    UIEffector::GetPropertyNames(in, forCopy);
}

bool UILocationEffector::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Speed)
    {
        if (!UIUtils::ParsePoint(value, mSpeed))
            return false;
        CalculateHeartbeatSkips();
        return true;
    }
    if (name == PropertyName::TargetLocation)
    {
        if (!UIUtils::ParsePoint(value, mLocationTarget))
            return false;
        CalculateHeartbeatSkips();
        return true;
    }
    return UIEffector::SetProperty(name, value);
}

bool UILocationEffector::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Speed)
        return UIUtils::FormatPoint(value, mSpeed);
    if (name == PropertyName::TargetLocation)
        return UIUtils::FormatPoint(value, mLocationTarget);
    return UIEffector::GetProperty(name, value);
}

// one heartbeat's worth of pixels towards the target on each axis. Stop when the widget is not a widget or is already at the target, or
// when both axes arrive at this step.
UIEffector::EffectResult UILocationEffector::Effect(UIBaseObject *theObject)
{
    if (!theObject->IsA(TUIWidget))
        return Stop;
    UIWidget &widget = *static_cast<UIWidget *>(theObject);
    UIPoint current = widget.GetLocation();
    if (current == mLocationTarget)
        return Stop;
    bool keepGoing = UIEffectorStepper::stepAxis(current.x, mLocationTarget.x, mStepper.change.x);
    if (UIEffectorStepper::stepAxis(current.y, mLocationTarget.y, mStepper.change.y))
        keepGoing = true;
    widget.SetLocation(current, false);
    return keepGoing ? Continue : Stop;
}
