// SkeletalAnimationNotification.cpp -- the notification block of SkeletalAnimation (slot +0xc and the state setters), built with the controller layer.
//
#include "AnimationNotification.h"
#include "Fatal.h"
#include "SkeletalAnimation.h"

namespace
{
    void checkReferenceCount(int referenceCount)
    {
        if (referenceCount < 1 || SkeletalAnimation::getMaxValidReferenceCount() < referenceCount)
            Fatal("SkeletalAnimation has invalid reference count [%d], valid range is [0 .. %d].", referenceCount, SkeletalAnimation::getMaxValidReferenceCount());
    }
}

void SkeletalAnimation::setNotification(AnimationNotification *notification, int channel)
{
    checkReferenceCount(m_referenceCount);
    if (notification != m_notification)
    {
        if (notification)
            notification->attachAnimation(channel, this);
        m_notification = notification;
    }
}

bool SkeletalAnimation::hasNotification() const
{
    checkReferenceCount(m_referenceCount);
    return m_notification != nullptr;
}

#define SWG_NOTIFY_STATE(function, address, state)                                                    \
    /* address */                                                                                      \
    void SkeletalAnimation::function(int channel)                                                      \
    {                                                                                                  \
        checkReferenceCount(m_referenceCount);                                                         \
        if (m_notification)                                                                            \
            m_notification->setState(channel, AnimationNotification::state);                           \
    }

SWG_NOTIFY_STATE(setStateInQueue, 0x007e9a20, NS_inQueue)
SWG_NOTIFY_STATE(setStatePlayInProgress, 0x007e9a60, NS_playInProgress)
SWG_NOTIFY_STATE(setStateStoppedNormal, 0x007e9aa0, NS_stoppedNormal)
SWG_NOTIFY_STATE(setStateStoppedExplicitlyStopped, 0x007e9ae0, NS_stoppedExplicitlyStopped)
SWG_NOTIFY_STATE(setStateStoppedInterrupted, 0x007e9b20, NS_stoppedInterrupted)
SWG_NOTIFY_STATE(setStateStoppedEjectedFromQueue, 0x007e9b60, NS_stoppedEjectedFromQueue)
SWG_NOTIFY_STATE(setStateSameTrackTrumped, 0x007e9ba0, NS_stoppedSameTrackTrumped)
SWG_NOTIFY_STATE(setStateStoppedMisbehaving, 0x007e9be0, NS_stoppedMisbehaving)

void SkeletalAnimation::handleAnimationMessage(int channel, const CrcString &animationMessage, float elapsedTimeSinceTrigger)
{
    checkReferenceCount(m_referenceCount);
    if (m_notification)
        m_notification->handleAnimationMessage(channel, animationMessage, elapsedTimeSinceTrigger);
}
