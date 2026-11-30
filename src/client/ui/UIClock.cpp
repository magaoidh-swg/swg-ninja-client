// UIClock.cpp -- see UIClock.h.
#include "UIClock.h"

#include "UIManager.h"

const char *const UIClock::TypeName = "Clock";
UIClock *UIClock::s_singleton = nullptr;

// the original also registers the clock with the UIManager
UIClock::UIClock() : mTime(0), mLastFrameTime(0) { UIManager::gUIManager().AddClock(this); }

UIClock::~UIClock()
{
    if (s_singleton == this)
        s_singleton = nullptr;
    if (UIManager::isUIReady())
        UIManager::gUIManager().RemoveClock(this);
}

bool UIClock::IsA(const UITypeID type) const { return type == TUIClock || type == TUIObject; }
const char *UIClock::GetTypeName() const { return TypeName; }
UIBaseObject *UIClock::Clone() const { return new UIClock; }

void UIClock::Advance(UITime by)
{
    if (by != 0)
    {
        mLastFrameTime = by;
        mTime += by;
        SendNotification(UINotification::ObjectChanged, this);   // context = the clock, not repeating
    }
}

UIClock &UIClock::gUIClock()
{
    if (!s_singleton)
        s_singleton = new UIClock;
    return *s_singleton;
}

void UIClock::ExplicitDestroy()
{
    UIClock *c = s_singleton;
    s_singleton = nullptr;
    if (c)
        c->Detach(nullptr);
}
