// UISizeEffector.cpp -- see UISizeEffector.h.
#include "UISizeEffector.h"

#include "UIClock.h"
#include "UIUtils.h"
#include "UIWidget.h"

const char *const UISizeEffector::TypeName = "SizeEffector";

const UILowerString UISizeEffector::PropertyName::Speed("Speed");
const UILowerString UISizeEffector::PropertyName::TargetSize("TargetSize");

// the effector listens to the UI clock for its whole life (UIClock::gUIClock.Listen)
UISizeEffector::UISizeEffector() : mSizeTarget(0, 0), mSpeed(0, 0)
{
    CalculateHeartbeatSkips();
    UIClock::gUIClock().Listen(this);
}

UISizeEffector::UISizeEffector(const UIPoint &targetSize, const UIPoint &speed) : mSizeTarget(targetSize), mSpeed(speed)
{
    CalculateHeartbeatSkips();
    UIClock::gUIClock().Listen(this);
}

// Deviation: the original reaches the clock through gUIClock (which would create one); with no clock there is nothing to stop listening to.
UISizeEffector::~UISizeEffector()
{
    if (UIClock *clock = UIClock::GetSingleton())
        clock->StopListening(this);
}

bool UISizeEffector::IsA(const UITypeID type) const { return type == TUISizeEffector || UIEffector::IsA(type); }
const char *UISizeEffector::GetTypeName() const { return TypeName; }
UIBaseObject *UISizeEffector::Clone() const { return new UISizeEffector; }

void UISizeEffector::SetSpeed(const UIPoint &speed)
{
    mSpeed = speed;
    CalculateHeartbeatSkips();
}

void UISizeEffector::SetTargetSize(const UIPoint &target)
{
    mSizeTarget = target;
    CalculateHeartbeatSkips();
}

void UISizeEffector::CalculateHeartbeatSkips() { mStepper.calculate(mSpeed); }

// the clock heartbeat
void UISizeEffector::Notify(UINotificationServer *, UIBaseObject *, Code) { mStepper.notify(); }

// Speed, TargetSize, then the base class's names
void UISizeEffector::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::Speed);
    in.push_back(PropertyName::TargetSize);
    UIEffector::GetPropertyNames(in, forCopy);
}

bool UISizeEffector::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Speed)
    {
        if (!UIUtils::ParsePoint(value, mSpeed))
            return false;
        CalculateHeartbeatSkips();
        return true;
    }
    if (name == PropertyName::TargetSize)
    {
        if (!UIUtils::ParsePoint(value, mSizeTarget))
            return false;
        CalculateHeartbeatSkips();
        return true;
    }
    return UIEffector::SetProperty(name, value);
}

bool UISizeEffector::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Speed)
        return UIUtils::FormatPoint(value, mSpeed);
    if (name == PropertyName::TargetSize)
        return UIUtils::FormatPoint(value, mSizeTarget);
    return UIEffector::GetProperty(name, value);
}

// one heartbeat's worth of pixels towards the target on each axis. Stop when the widget is not a widget or is already at the target, or
// when both axes arrive at this step.
UIEffector::EffectResult UISizeEffector::Effect(UIBaseObject *theObject)
{
    if (!theObject->IsA(TUIWidget))
        return Stop;
    UIWidget &widget = *static_cast<UIWidget *>(theObject);
    UIPoint current = widget.GetSize();
    if (current == mSizeTarget)
        return Stop;
    bool keepGoing = UIEffectorStepper::stepAxis(current.x, mSizeTarget.x, mStepper.change.x);
    if (UIEffectorStepper::stepAxis(current.y, mSizeTarget.y, mStepper.change.y))
        keepGoing = true;
    widget.SetSize(current);
    return keepGoing ? Continue : Stop;
}
