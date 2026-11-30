// UIDeformerRotate.h -- rotates the target's vertices around a focus point (or slides them in from it) over a duration, after an optional start delay.
#ifndef SWG_CLIENT_UI_UIDEFORMERROTATE_H
#define SWG_CLIENT_UI_UIDEFORMERROTATE_H

#include "UIDeformer.h"

class UIDeformerRotate : public UIDeformer
{
public:
    static const char *const TypeName;   // "DeformerRotate"

    struct PropertyName
    {
        static const UILowerString HorizontalActive;
        static const UILowerString HorizontalRight;
        static const UILowerString VerticalActive;
        static const UILowerString VerticalDown;
        static const UILowerString FromTheCenter;
        static const UILowerString Duration;
        static const UILowerString StartDelay;
        static const UILowerString SlideIn;
        static const UILowerString RotateStart;
        static const UILowerString RotateStop;
        static const UILowerString RotateStopAndHold;
    };

    UIDeformerRotate();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual EffectResult Effect(UIBaseObject *theObject);
    virtual bool Deform(UICanvas &canvas, const UIFloatPoint *points, UIFloatPoint *out, size_t count);
    virtual UIFloatPoint GetDeformedScale() const;
    virtual void Notify(UINotificationServer *, UIBaseObject *, UINotification::Code);

    float TotalTime() const { return mStartDelay + mDuration; }

    bool GetHorizontalActive() const { return mHorizontalActive; }
    bool GetHorizontalRight() const { return mHorizontalRight; }
    bool GetVerticalActive() const { return mVerticalActive; }
    bool GetVerticalDown() const { return mVerticalDown; }
    bool GetFromTheCenter() const { return mFromTheCenter; }
    float GetDuration() const { return mDuration; }
    float GetTimeSeconds() const { return mTimeSeconds; }
    float GetStartDelay() const { return mStartDelay; }
    bool GetSlideIn() const { return mSlideIn; }
    bool GetTriggerEffect() const { return mTriggerEffect; }
    float GetRotateStart() const { return mRotateStart; }
    float GetRotateStop() const { return mRotateStop; }
    bool GetRotateStopAndHold() const { return mRotateStopAndHold; }
    bool GetTimerDirty() const { return mTimerDirty; }

protected:
    virtual void OnTargetChanged(UIWidget *newTarget, UIWidget *oldTarget);
    virtual ~UIDeformerRotate();

private:
    UIDeformerRotate(const UIDeformerRotate &);
    UIDeformerRotate &operator=(const UIDeformerRotate &);

    void updatePoint(float timeLerp, float rotationRadians, const UIFloatPoint &focus, const UIFloatPoint *pointIn, UIFloatPoint *pointOut) const;

    bool mHorizontalActive;     // +60
    bool mHorizontalRight;      // +61
    bool mVerticalActive;       // +62
    bool mVerticalDown;         // +63
    bool mFromTheCenter;        // +64
    float mDuration;            // +68
    float mTimeSeconds;         // +6c
    float mStartDelay;          // +70
    bool mSlideIn;              // +74
    bool mTriggerEffect;        // +75
    float mRotateStart;         // +78
    float mRotateStop;          // +7c
    bool mRotateStopAndHold;    // +80
    bool mTimerDirty;           // +81
    UIFloatPoint mCanvasScale;  // +84
};

#endif
