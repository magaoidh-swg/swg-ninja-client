// MaskedPrioritySkeletalAnimation.h -- wraps an animation and overrides its transform priorities per transform (in-group / out-of-group of a TransformMask)
// and its locomotion priority.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_MASKEDPRIORITYSKELETALANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_MASKEDPRIORITYSKELETALANIMATION_H

#include "AnimationVariantsCommon.h"
#include <vector>

class TransformMask;

class MaskedPrioritySkeletalAnimation : public SkeletalAnimation
{
public:
    MaskedPrioritySkeletalAnimation(SkeletalAnimation &animation, const TransformNameMap &transformNameMap, const TransformMask &transformMask,
                                    int inGroupTransformPriority, int outGroupTransformPriority, int locomotionPriority);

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
    virtual ~MaskedPrioritySkeletalAnimation();

private:
    SkeletalAnimation *m_animation;               // +0x10
    std::vector<int>   m_transformPriorities;     // +0x14
    int                m_locomotionPriority;      // +0x18
};

#endif
