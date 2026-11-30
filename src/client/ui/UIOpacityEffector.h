// UIOpacityEffector.h -- fades a widget's opacity (or background opacity) towards a target, optionally cycling between two targets.
#ifndef SWG_CLIENT_UI_UIOPACITYEFFECTOR_H
#define SWG_CLIENT_UI_UIOPACITYEFFECTOR_H

#include "UIEffector.h"

class UIWidget;

class UIOpacityEffector : public UIEffector
{
public:
    static const char *const TypeName;   // "OpacityEffector"

    struct PropertyName
    {
        static const UILowerString Speed;
        static const UILowerString TargetOpacity;
        static const UILowerString TargetOpacity2;
        static const UILowerString Background;
        static const UILowerString Cycling;
    };

    UIOpacityEffector();
    UIOpacityEffector(float targetOpacity, float targetOpacity2, float opacitySpeed, bool isCycling);

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual EffectResult Effect(UIBaseObject *theObject);

    void SetTargetOpacity(float v) { mTargetOpacity = v; }
    void SetTargetOpacity2(float v) { mTargetOpacity2 = v; }
    void SetOpacitySpeed(float v);
    float GetTargetOpacity() const { return mTargetOpacity; }
    float GetTargetOpacity2() const { return mTargetOpacity2; }
    float GetOpacitySpeed() const { return mOpacitySpeed; }
    float GetOpacityStep() const { return mOpacityStep; }
    bool GetBackground() const { return mBackground; }
    bool GetCycling() const { return mCycling; }

protected:
    virtual ~UIOpacityEffector();

private:
    EffectResult handleOpacityChange(UIWidget &widget, float targetOpacity) const;

    bool mBackground;        // +40
    float mTargetOpacity;    // +44
    float mTargetOpacity2;   // +48
    float mOpacitySpeed;     // +4c
    float mOpacityStep;      // +50
    bool mCycling;           // +54
};

#endif
