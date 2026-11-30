// UISliderbar.h -- the slider: an integer value between a lower and an upper limit (optionally capped by an "upper limit allowed"), shown as a thumb on a track.
#ifndef SWG_CLIENT_UIDATA_UISLIDERBAR_H
#define SWG_CLIENT_UIDATA_UISLIDERBAR_H

#include "UISliderbase.h"

class UISliderbar : public UISliderbase
{
public:
    static const char *const TypeName;   // "Sliderbar"

    struct PropertyName
    {
        static const UILowerString LowerLimit, UpperLimit, UpperLimitAllowed, UpperLimitAllowedEnabled, Value;
    };

    UISliderbar();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    virtual long GetDesiredThumbSize(long range) const;
    virtual long GetDesiredThumbPosition(long range) const;
    virtual void IncrementValue(bool page, bool upDown, bool notify = true);
    virtual void UpdateValueFromThumbPosition(long position, long range, bool notify = true);
    virtual bool GetDesiredDisabledTrackPosition(long range, long &pos) const;

    void SetValue(long value, bool notify = true);
    long GetValue() const { return mValue; }
    void SetUpperLimitAllowed(long value, bool notify = true);
    long GetUpperLimitAllowed() const { return mUpperLimitAllowed; }
    void SetUpperLimit(long value, bool notify = true);
    long GetUpperLimit() const { return mUpperLimit; }
    void SetLowerLimit(long value, bool notify = true);
    long GetLowerLimit() const { return mLowerLimit; }
    void SetUpperLimitAllowedEnabled(bool b);
    bool GetUpperLimitAllowedEnabled() const { return mUpperLimitAllowedEnabled; }

protected:
    virtual ~UISliderbar();

private:
    UISliderbar(const UISliderbar &);
    UISliderbar &operator=(const UISliderbar &);

    long mLowerLimit;
    long mUpperLimit;
    long mUpperLimitAllowed;
    long mValue;
    bool mUpperLimitAllowedEnabled;
};

#endif
