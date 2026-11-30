// UISliderbase.h -- common base of the slider bar and the scroll bar: a page that owns six transient buttons (start, end, thumb, track, disabled track,
// overlay) laid out by a UISliderbarStyle, and the thumb / auto-repeat behaviour.
#ifndef SWG_CLIENT_UIDATA_UISLIDERBASE_H
#define SWG_CLIENT_UIDATA_UISLIDERBASE_H

#include "UINotification.h"
#include "UIPage.h"

class UIButton;
class UISliderbarStyle;

class UISliderbase : public UIPage
{
public:
    static const char *const TypeName;   // "Sliderbase"

    struct PropertyName
    {
        static const UILowerString OnSliderChange, Style, ValueUpdateContinuous;
    };

    enum ButtonType { BT_start = 0, BT_end, BT_thumb, BT_track, BT_trackDisabled, BT_overlay, BT_numButtonTypes };

    UISliderbase();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual bool ProcessMessage(const UIMessage &);
    virtual UIStyle *GetStyle() const;
    virtual void Render(UICanvas &) const;

    void SetStyle(UISliderbarStyle *);
    UISliderbarStyle *GetSliderbarStyle() const { return mStyle; }

    // the six virtual hooks (slots 61..69)
    virtual long GetDesiredThumbSize(long range) const;
    virtual long GetDesiredThumbPosition(long range) const = 0;                 // [62]
    virtual void IncrementValue(bool page, bool upDown, bool notify = true) = 0;   // [63]
    virtual void UpdateValueFromThumbPosition(long position, long range, bool notify = true) = 0;   // [64]
    virtual void UpdatePerFrame();
    virtual bool GetDesiredDisabledTrackPosition(long range, long &pos) const;
    virtual void PrivateOnActivate(UIWidget *context);
    virtual bool PrivateOnMessage(UIWidget *context, const UIMessage &msg);
    virtual void PrivateNotify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code code);

    UIButton *GetThumb() const { return mButtons[BT_thumb]; }
    UIButton *GetSliderButton(ButtonType type) const { return mButtons[type]; }
    void IncrementValueInternal(bool page, bool upDown, bool notify = true);
    void UpdateThumbAndOverlay() const;
    bool GetValueUpdateContinuous() const { return mValueUpdateContinuous; }
    unsigned long GetLastIncrementTime() const { return mLastIncrementTime; }
    long GetThumbMouseOffset() const { return mThumbMouseOffset; }
    bool GetAutoPress(int i) const { return mAutoPress[i]; }

protected:
    virtual ~UISliderbase();
    void UpdateFromStyle();

private:
    class PrivateCallback;
    friend class PrivateCallback;

    UISliderbase(const UISliderbase &);
    UISliderbase &operator=(const UISliderbase &);

    UISliderbarStyle *mStyle;
    bool mValueUpdateContinuous;
    UIButton *mButtons[BT_numButtonTypes];
    unsigned long mLastIncrementTime;
    bool mAutoPress[2];
    long mThumbMouseOffset;
    PrivateCallback *mPrivateCallback;
};

#endif
