// UILocationEffector.h -- moves a widget's location towards a target at a speed given in pixels per second (one UI clock heartbeat is 1/60 s).
#ifndef SWG_CLIENT_UI_UILOCATIONEFFECTOR_H
#define SWG_CLIENT_UI_UILOCATIONEFFECTOR_H

#include "UIEffector.h"
#include "UIEffectorStepper.h"
#include "UINotification.h"

class UILocationEffector : public UIEffector, public UINotification
{
public:
    static const char *const TypeName;   // "LocationEffector"

    struct PropertyName
    {
        static const UILowerString Speed;
        static const UILowerString TargetLocation;
    };

    UILocationEffector();
    UILocationEffector(const UIPoint &targetLocation, const UIPoint &speed);

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual EffectResult Effect(UIBaseObject *theObject);
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, Code notificationCode);

    const UIPoint &GetTargetLocation() const { return mLocationTarget; }
    const UIPoint &GetSpeed() const { return mSpeed; }
    void SetSpeed(const UIPoint &speed);
    void SetTargetLocation(const UIPoint &target);

protected:
    virtual ~UILocationEffector();

private:
    void CalculateHeartbeatSkips();

    UIPoint mLocationTarget;         // +44
    UIPoint mSpeed;             // +4c
    UIEffectorStepper mStepper; // +54 .. +6c
};

#endif
