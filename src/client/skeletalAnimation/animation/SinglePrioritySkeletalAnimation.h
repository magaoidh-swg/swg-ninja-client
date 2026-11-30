// SinglePrioritySkeletalAnimation.h -- wraps an animation and reports one fixed transform priority and one fixed locomotion priority.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_SINGLEPRIORITYSKELETALANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_SINGLEPRIORITYSKELETALANIMATION_H

#include "AnimationVariantsCommon.h"

class SinglePrioritySkeletalAnimation : public SkeletalAnimation
{
public:
    SinglePrioritySkeletalAnimation(SkeletalAnimation &animation, int transformPriority, int locomotionPriority);

    virtual bool  alterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining);
    virtual void  startNewCycle();
    virtual int   getTransformCount() const;
    virtual void  evaluateTransformComponents(int index, Quaternion &rotation, Vector &translation);
    virtual int   getTransformPriority(int index) const;
    virtual int   getLocomotionPriority() const;
    virtual void  getScaledLocomotion(Quaternion &rotation, Vector &translation) const;
    virtual float getCycleScaledLocomotionDistance() const;
    virtual int   getFrameCount() const;
    virtual float getRecordedFramesPerSecond() const;
    virtual void  setPlaybackFramesPerSecond(float playbackFramesPerSecond);
    virtual float getPlaybackFramesPerSecond() const;
    virtual int   getMessageCount() const;
    virtual const CrcLowerString &getMessageName(int index) const;
    virtual void  getSignaledMessages(std::vector<int> &signaledMessageIndices, std::vector<float> &elapsedTimeSinceSignal) const;
    virtual SkeletalAnimation *resolveSkeletalAnimation();

protected:
    virtual ~SinglePrioritySkeletalAnimation();

private:
    SkeletalAnimation *m_animation;             // +0x10
    int                m_transformPriority;     // +0x14
    int                m_locomotionPriority;    // +0x18
};

#endif
