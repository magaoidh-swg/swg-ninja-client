// UIEffector.h -- base class of the UI effectors: small objects the UIManager steps once per UI clock notification against a target object
// (a widget) until they report Stop (opacity / colour / location / size / scroll-location / rotation fades of the .ui files: "OnShowEffector",
// "OnHoverInEffector", ... properties name an effector object by path).
#ifndef SWG_CLIENT_UI_UIEFFECTOR_H
#define SWG_CLIENT_UI_UIEFFECTOR_H

#include "UIBaseObject.h"

class UIEffector : public UIBaseObject
{
public:
    // EffectResult: Effect() returns Continue (0) to be stepped again at the next clock notification, Stop (1) to be removed from the manager.
    enum EffectResult { Continue = 0, Stop = 1 };

    struct PropertyName
    {
        static const UILowerString SoundOnActivate;
        static const UILowerString SoundOnDeactivate;
        static const UILowerString SoundOnDelayActivate;
    };

    UIEffector();

    virtual bool IsA(const UITypeID) const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    virtual EffectResult Effect(UIBaseObject *theObject) = 0;                      // slot 29
    virtual EffectResult OnCreate(UIBaseObject *theObject);                        // Continue
    virtual void OnDestroy(UIBaseObject *theObject);

    void PlaySoundActivate() const;
    void PlaySoundDeactivate() const;
    void PlaySoundDelay() const;

protected:
    virtual ~UIEffector();

private:
    UIEffector(const UIEffector &);
    UIEffector &operator=(const UIEffector &);

    UIString mSoundOnActivate;          // +1c
    UIString mSoundOnDeactivate;        // +28
    UIString mSoundOnDelayActivate;     // +34
};

#endif
