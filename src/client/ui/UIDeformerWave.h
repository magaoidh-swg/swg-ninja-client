// UIDeformerWave.h -- warps the target's vertices with a sine wave (x and y independently), optionally interpolating strength and frequency over a duration.
#ifndef SWG_CLIENT_UI_UIDEFORMERWAVE_H
#define SWG_CLIENT_UI_UIDEFORMERWAVE_H

#include "UIDeformer.h"

class UIDeformerWave : public UIDeformer
{
public:
    static const char *const TypeName;   // "DeformerWave"

    struct PropertyName
    {
        static const UILowerString Strength;
        static const UILowerString StrengthEnd;
        static const UILowerString Rate;
        static const UILowerString RateEnd;
        static const UILowerString Duration;
        static const UILowerString Interpolate;
    };

    UIDeformerWave();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual EffectResult Effect(UIBaseObject *theObject);
    virtual bool Deform(UICanvas &canvas, const UIFloatPoint *points, UIFloatPoint *out, size_t count);
    virtual void Notify(UINotificationServer *, UIBaseObject *, UINotification::Code);

    void SetDuration(float duration);
    void SetInterpolate(bool interpolate);

    const UIFloatPoint &GetStrength() const { return mStrength; }
    const UIFloatPoint &GetStrengthEnd() const { return mStrengthEnd; }
    const UIFloatPoint &GetRate() const { return mRate; }
    const UIFloatPoint &GetRateEnd() const { return mRateEnd; }
    float GetDuration() const { return mDuration; }
    float GetTime() const { return mTime; }
    bool GetInterpolate() const { return mInterpolate; }

protected:
    virtual void OnTargetChanged(UIWidget *newTarget, UIWidget *oldTarget);
    virtual ~UIDeformerWave();

private:
    UIDeformerWave(const UIDeformerWave &);
    UIDeformerWave &operator=(const UIDeformerWave &);

    UIFloatPoint mStrength;      // +60
    UIFloatPoint mStrengthEnd;   // +68
    UIFloatPoint mRate;          // +70
    UIFloatPoint mRateEnd;       // +78
    float mDuration;             // +80
    float mTime;                 // +84
    bool mInterpolate;           // +88
};

#endif
