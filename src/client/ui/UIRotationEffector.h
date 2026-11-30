// UIRotationEffector.h -- spins a widget: its rotation (a fraction of a turn, 0..1) advances every heartbeat by 1 / (period * 60), either for ever
// (Cycling) or until it reaches Target.
#ifndef SWG_CLIENT_UI_UIROTATIONEFFECTOR_H
#define SWG_CLIENT_UI_UIROTATIONEFFECTOR_H

#include "UIEffector.h"

class UIRotationEffector : public UIEffector
{
public:
    static const char *const TypeName;   // "RotationEffector"

    struct PropertyName
    {
        static const UILowerString Period;
        static const UILowerString Cycling;
        static const UILowerString Target;
    };

    UIRotationEffector();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual EffectResult Effect(UIBaseObject *theObject);

    void SetPeriod(float period);
    float GetPeriod() const { return mPeriod; }
    float GetStep() const { return mStep; }
    bool GetCycling() const { return mCycling; }
    float GetTarget() const { return mTarget; }

protected:
    virtual ~UIRotationEffector();

private:
    float mPeriod;     // +40
    float mStep;       // +44
    bool mCycling;     // +48
    float mTarget;     // +4c
};

#endif
