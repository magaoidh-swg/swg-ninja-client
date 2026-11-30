// UIColorEffector.h -- fades a widget's colour (or background colour / background tint / button icon colour) towards a target colour, optionally
// cycling between two targets and restoring the original colour when it is cancelled.
#ifndef SWG_CLIENT_UI_UICOLOREFFECTOR_H
#define SWG_CLIENT_UI_UICOLOREFFECTOR_H

#include "UIEffector.h"

class UIWidget;

class UIColorEffector : public UIEffector
{
public:
    static const char *const TypeName;   // "ColorEffector"

    struct PropertyName
    {
        static const UILowerString Speed;
        static const UILowerString TargetColor;
        static const UILowerString TargetColor2;
        static const UILowerString Cycling;
        static const UILowerString Background;
        static const UILowerString BackgroundTint;
        static const UILowerString Icon;
        static const UILowerString RestoreColor;
    };

    UIColorEffector();
    UIColorEffector(const UIColor &targetColor, float speed, bool background, bool backgroundTint, bool icon);

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual EffectResult Effect(UIBaseObject *theObject);
    virtual EffectResult OnCreate(UIBaseObject *theObject);
    virtual void OnDestroy(UIBaseObject *theObject);

    void SetTargetColor(const UIColor &c) { mTargetColor = c; }
    void SetTargetColor2(const UIColor &c) { mTargetColor2 = c; }
    void SetSpeed(float speed);                                                    // the step is (unsigned char)(speed * 4.25f)
    const UIColor &GetTargetColor() const { return mTargetColor; }
    const UIColor &GetTargetColor2() const { return mTargetColor2; }
    float GetSpeed() const { return mSpeed; }
    unsigned char GetStep() const { return mStep; }
    bool GetBackground() const { return mBackground; }
    bool GetBackgroundTint() const { return mBackgroundTint; }
    bool GetIcon() const { return mIcon; }
    bool GetCycling() const { return mCycling; }
    bool GetRestoreColor() const { return mRestoreColor; }

protected:
    virtual ~UIColorEffector();

private:
    UIColor GetCurrentColor(const UIWidget *widget) const;
    void SetCurrentColor(UIWidget *widget, const UIColor &color);
    EffectResult handleColorChange(UIWidget *widget, const UIColor &targetColor);

    bool mBackground;         // +40
    bool mBackgroundTint;     // +41
    bool mIcon;               // +42
    UIColor mTargetColor;     // +43
    UIColor mTargetColor2;    // +47
    bool mCycling;            // +4b
    float mSpeed;             // +4c
    unsigned char mStep;      // +50
    UIColor mOriginalColor;   // +51
    bool mRestoreColor;       // +55
};

#endif
