// UIScrollLocationEffector.h -- moves a widget's scroll location towards a target at a speed given in pixels per second (one UI clock heartbeat is 1/60 s).
#ifndef SWG_CLIENT_UI_UISCROLLLOCATIONEFFECTOR_H
#define SWG_CLIENT_UI_UISCROLLLOCATIONEFFECTOR_H

#include "UIEffector.h"
#include "UIEffectorStepper.h"
#include "UINotification.h"

class UIScrollLocationEffector : public UIEffector, public UINotification
{
public:
    static const char *const TypeName;   // "ScrollLocationEffector"

    struct PropertyName
    {
        static const UILowerString Speed;
        static const UILowerString TargetScrollLocation;
    };

    UIScrollLocationEffector();
    UIScrollLocationEffector(const UIPoint &targetScrollLocation, const UIPoint &speed);

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual EffectResult Effect(UIBaseObject *theObject);
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, Code notificationCode);

    const UIPoint &GetTargetScrollLocation() const { return mScrollLocationTarget; }
    const UIPoint &GetSpeed() const { return mSpeed; }
    void SetSpeed(const UIPoint &speed);
    void SetTargetScrollLocation(const UIPoint &target);

protected:
    virtual ~UIScrollLocationEffector();

private:
    void CalculateHeartbeatSkips();

    UIPoint mScrollLocationTarget;         // +44
    UIPoint mSpeed;             // +4c
    UIEffectorStepper mStepper; // +54 .. +6c
};

#endif
