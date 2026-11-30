// SkeletalAnimation.h -- SkeletalAnimation (instance base class), TransformNameMap, AnimationEnvironment (subset).
//
// TransformNameMap (abstract): vtable slots used by the animations: +0xc getTransformCount, +0x10 getTransformName(i).
// AnimationEnvironment: see animation/AnimationEnvironment.h.
#ifndef SWG_CLIENT_SKELETALANIMATION_SKELETALANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_SKELETALANIMATION_H

#include "AnimationEnvironment.h"
#include "CrcStrings.h"
#include "Quaternion.h"
#include "Vector.h"
#include <map>
#include <string>
#include <vector>

class SkeletalAnimationTemplate;
class AnimationNotification;

// ----------------------------------------------------------------------------------------------------------------------
class TransformNameMap
{
public:
    virtual ~TransformNameMap() {}
    virtual void findTransformIndex(CrcString const &name, int *transformIndex, bool *found) const = 0;
    virtual int  getTransformIndex(CrcString const &name) const = 0;
    virtual int  getTransformCount() const = 0;                           // vtable +0xc
    virtual CrcString const &getTransformName(int index) const = 0;       // vtable +0x10
};

// ----------------------------------------------------------------------------------------------------------------------
class SkeletalAnimation
{
public:
    void fetch() const { ++m_referenceCount; }
    void release() const;                                  // Fatal when the count is outside [1 .. maxValidReferenceCount], decrement, virtual delete at 0
    int  getReferenceCount() const { return m_referenceCount; }
    const SkeletalAnimationTemplate *getSkeletalAnimationTemplate() const { return m_skeletalAnimationTemplate; }

    virtual bool  alterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining) = 0;
    virtual void  startNewCycle() = 0;
    virtual int   getTransformCount() const = 0;
    virtual void  evaluateTransformComponents(int index, Quaternion &rotation, Vector &translation) = 0;
    virtual int   getTransformPriority(int index) const = 0;
    virtual int   getLocomotionPriority() const = 0;
    virtual void  getScaledLocomotion(Quaternion &rotation, Vector &translation) const = 0;
    virtual float getCycleScaledLocomotionDistance() const = 0;
    virtual int   getFrameCount() const = 0;
    virtual float getRecordedFramesPerSecond() const = 0;
    virtual void  setPlaybackFramesPerSecond(float playbackFramesPerSecond) = 0;
    virtual float getPlaybackFramesPerSecond() const = 0;
    virtual int   getMessageCount() const = 0;
    virtual const CrcLowerString &getMessageName(int index) const = 0;
    virtual void  getSignaledMessages(std::vector<int> &signaledMessageIndices, std::vector<float> &elapsedTimeSinceSignal) const = 0;
    virtual SkeletalAnimation *resolveSkeletalAnimation() = 0;

    // non-virtual helpers of the base class (all start with the reference count validity check)
    static void install(int maxValidReferenceCount);        // the value comes from ClientSkeletalAnimation/animationMaxValidReferenceCount, default 15
    static void remove();
    static int  getMaxValidReferenceCount();
    void getTransformPriorityRange(int &minimum, int &maximum) const;
    const CrcString &getTemplateName() const;               // first non-empty template name along the resolveSkeletalAnimation chain, else the empty string
    // -1 when `b` has the lower locomotion priority number, +1 when `a` has, else 0 (compares vtable slot 5)
    static int compareLocomotionPriority(const SkeletalAnimation &a, const SkeletalAnimation &b);
    // compares the transform priority ranges: -1 when b's maximum is below a's minimum, +1 when a's maximum is below b's minimum, else 0
    static int compareTransformPriorityRange(const SkeletalAnimation &a, const SkeletalAnimation &b);
    // the common verdict of the two comparisons above when they agree, else 0
    static int comparePriority(const SkeletalAnimation &a, const SkeletalAnimation &b);

    // ---- notification slot (+0xc), defined in controller/SkeletalAnimationNotification.cpp.  The channel is the index of the controller that plays the animation. ----
    // if `notification` differs from the slot, a non-null notification attaches this animation to its channel (AnimationNotification::attachAnimation,
    // which fetches the animation), then the slot is overwritten.  The slot is a plain pointer (no reference on the notification).
    void setNotification(AnimationNotification *notification, int channel);
    bool hasNotification() const;
    AnimationNotification *getNotification() const { return m_notification; }
    void setStateInQueue(int channel);                           // NS_inQueue (2)
    void setStatePlayInProgress(int channel);                    // NS_playInProgress (3)
    void setStateStoppedNormal(int channel);                     // NS_stoppedNormal (5)
    void setStateStoppedExplicitlyStopped(int channel);          // NS_stoppedExplicitlyStopped (6)
    void setStateStoppedInterrupted(int channel);                // NS_stoppedInterrupted (7)
    void setStateStoppedEjectedFromQueue(int channel);           // NS_stoppedEjectedFromQueue (8)
    void setStateSameTrackTrumped(int channel);                  // NS_stoppedSameTrackTrumped (9)
    void setStateStoppedMisbehaving(int channel);                // NS_stoppedMisbehaving (10)
    // forwards to the notification's virtual handleAnimationMessage (vtable slot 0) when one is attached
    void handleAnimationMessage(int channel, const CrcString &animationMessage, float elapsedTimeSinceTrigger);

protected:
    explicit SkeletalAnimation(const SkeletalAnimationTemplate *skeletalAnimationTemplate);
    virtual ~SkeletalAnimation();

private:
    SkeletalAnimation(const SkeletalAnimation &);
    SkeletalAnimation &operator=(const SkeletalAnimation &);

    mutable int                      m_referenceCount;          // +4
    const SkeletalAnimationTemplate *m_skeletalAnimationTemplate;   // +8
    AnimationNotification           *m_notification;               // +0xc
};

#endif
