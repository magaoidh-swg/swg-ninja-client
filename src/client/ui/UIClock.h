// UIClock.h -- the UI animation clock. The singleton's time is the "animation state" the image styles pick their frame from (UIImage::Render ->
// GetAnimationState = gUIClock.GetTime).
#ifndef SWG_CLIENT_UI_UICLOCK_H
#define SWG_CLIENT_UI_UICLOCK_H

#include "UIBaseObject.h"
#include "UINotification.h"

class UIClock : public UIBaseObject, public UINotificationServer
{
public:
    static const char *const TypeName;   // "Clock"

    UIClock();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;

    UITime GetTime() const { return mTime; }
    UITime GetLastFrameTime() const { return mLastFrameTime; }
    void Advance(UITime by);
    void Reset() { mTime = 0; }

    static UIClock &gUIClock();
    static UIClock *GetSingleton() { return s_singleton; }
    static void ExplicitDestroy();

protected:
    virtual ~UIClock();

private:
    UIClock(const UIClock &);
    UIClock &operator=(const UIClock &);

    UITime mTime;
    UITime mLastFrameTime;
    static UIClock *s_singleton;
};

#endif
