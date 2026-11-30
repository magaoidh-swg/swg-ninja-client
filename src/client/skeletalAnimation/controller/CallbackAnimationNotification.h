// CallbackAnimationNotification.h -- an AnimationNotification that forwards animation messages to a list of callbacks.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_CALLBACKANIMATIONNOTIFICATION_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_CALLBACKANIMATIONNOTIFICATION_H

#include "AnimationNotification.h"

class CallbackAnimationNotification : public AnimationNotification
{
public:
    typedef void (*Callback)(void *context, int channel, const CrcString &animationMessage, float elapsedTimeSinceTrigger);

    static void install();
    static void remove();

    CallbackAnimationNotification();
    void addCallback(Callback callback, void *context);
    void removeCallback(Callback callback, void *context);
    virtual void handleAnimationMessage(int channel, const CrcString &animationMessage, float elapsedTimeSinceTrigger);
    int  getCallbackCount() const { return static_cast<int>(m_callbacks.size()); }

private:
    CallbackAnimationNotification(const CallbackAnimationNotification &);
    CallbackAnimationNotification &operator=(const CallbackAnimationNotification &);

    struct CallbackInfo
    {
        Callback m_callback;
        void    *m_context;
    };
    std::vector<CallbackInfo> m_callbacks;    // +0x1c
};

#endif
