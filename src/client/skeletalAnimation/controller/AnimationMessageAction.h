// AnimationMessageAction.h -- playback action that waits for a named animation message of the actor's primary animation controller.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ANIMATIONMESSAGEACTION_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ANIMATIONMESSAGEACTION_H

#include "CrcStrings.h"
#include "PlaybackAction.h"

class AnimationMessageActionTemplate;
class TransformAnimationController;

class AnimationMessageAction : public PlaybackAction
{
public:
    explicit AnimationMessageAction(const AnimationMessageActionTemplate &triggerTemplate);
    virtual ~AnimationMessageAction();
    virtual void notifyActorAdded(PlaybackScript &playbackScript, int actorIndex);
    virtual void notifyRemovingActor(PlaybackScript &playbackScript, int actorIndex);
    virtual bool update(float deltaTime, PlaybackScript &script);

    bool messageWasReceived() const { return m_messageReceived; }
    int  getCallbackId() const { return m_callbackId; }

private:
    static void receiveAnimationMessageCallback(void *context, const CrcLowerString &animationMessageName, const TransformAnimationController *controller);
    void handleAnimationMessage(const CrcString &messageName);
    AnimationMessageAction(const AnimationMessageAction &);
    AnimationMessageAction &operator=(const AnimationMessageAction &);

    CrcLowerString               *m_messageName;           // +8
    TransformAnimationController *m_animationController;   // +0xc
    int                           m_callbackId;            // +0x10
    bool                          m_messageReceived;       // +0x14
    bool                          m_useTemplate;           // +0x15
    int                           m_actorIndex;            // +0x18
};

#endif
