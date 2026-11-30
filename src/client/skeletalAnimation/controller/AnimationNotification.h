// AnimationNotification.h -- observer of the animations an object plays through the controller channels (play state per channel, animation messages).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ANIMATIONNOTIFICATION_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ANIMATIONNOTIFICATION_H

#include "AnimationTrackId.h"
#include "CrcStrings.h"
#include "Object.h"
#include "Watcher.h"
#include <vector>

class SkeletalAnimation;
class TrackAnimationController;

class AnimationNotification
{
    friend class SkeletalAnimation;
    friend class TrackAnimationController;
    friend class TransformAnimationResolver;

public:
    enum NotificationState
    {
        NS_noAnimationAttached = 0,
        NS_attached = 1,
        NS_inQueue = 2,
        NS_playInProgress = 3,
        NS_MARKER_noMorePlay = 4,       // never set as a state: any larger value means the animation is done
        NS_stoppedNormal = 5,
        NS_stoppedExplicitlyStopped = 6,
        NS_stoppedInterrupted = 7,
        NS_stoppedEjectedFromQueue = 8,
        NS_stoppedSameTrackTrumped = 9,
        NS_stoppedMisbehaving = 10
    };

    static void        install();
    static void        remove();
    static const char *getStateName(NotificationState state);

    AnimationNotification();

    void               associateObject(Object *object);
    void               fetch() const;
    void               release() const;
    int                getReferenceCount() const { return m_referenceCount; }
    int                getChannelCount() const;
    NotificationState  getState(int channel) const;
    bool               isAnimationDone(int channel) const;
    void               stopAnimation(int channel);
    SkeletalAnimation *fetchAnimation(int channel);

    // vtable slot 0 (empty in the base class)
    virtual void       handleAnimationMessage(int channel, const CrcString &animationMessage, float elapsedTimeSinceTrigger);
    virtual ~AnimationNotification();

    Object            *getOwnerObject() const { return m_ownerObject.getPointer(); }
    // test support: the channel count is normally set by TransformAnimationResolver::playAction
    void               setChannelCountForTesting(int channelCount) { setChannelCount(channelCount); }

private:
    class ChannelData
    {
    public:
        explicit ChannelData(SkeletalAnimation *animation);
        ~ChannelData();
        void               setControllerInfo(TrackAnimationController *controller, const AnimationTrackId &trackId);
        void               setState(NotificationState state) { m_state = state; }
        void               stopAnimation();
        SkeletalAnimation *fetchAnimation();
        NotificationState  getState() const { return m_state; }
    private:
        ChannelData(const ChannelData &);
        ChannelData &operator=(const ChannelData &);
        SkeletalAnimation        *m_animation;      // +0
        NotificationState         m_state;          // +4
        TrackAnimationController *m_controller;     // +8
        AnimationTrackId          m_trackId;        // +0xc
    };

    AnimationNotification(const AnimationNotification &);
    AnimationNotification &operator=(const AnimationNotification &);

    void         setChannelCount(int channelCount);
    void         attachAnimation(int channel, SkeletalAnimation *animation);
    void         setControllerInfo(int channel, TrackAnimationController *controller, const AnimationTrackId &trackId);
    void         setState(int channel, NotificationState state);
    ChannelData *getChannel(int index);

    mutable int                m_referenceCount;     // +4
    std::vector<ChannelData *> m_channelDataVector;  // +8 (begin, end, capacity)
    Watcher<Object>            m_ownerObject;        // +0x14
};

#endif
