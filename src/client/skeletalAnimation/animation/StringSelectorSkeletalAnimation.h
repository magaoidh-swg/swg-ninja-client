// StringSelectorSkeletalAnimation.h -- plays the child animation that the template maps to the current value of a named environment string.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STRINGSELECTORSKELETALANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_STRINGSELECTORSKELETALANIMATION_H

#include "AnimationVariantsCommon.h"

class StringSelectorSkeletalAnimationTemplate;

class StringSelectorSkeletalAnimation : public SkeletalAnimation
{
public:
    StringSelectorSkeletalAnimation(const StringSelectorSkeletalAnimationTemplate &animationTemplate, AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap);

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

    int getCurrentIndexForTesting() const { return m_currentIndex; }

protected:
    virtual ~StringSelectorSkeletalAnimation();

private:
    int selectAnimation();

    const CrcLowerString          *m_variable;          // +0x10
    CrcLowerString                *m_previousValue;     // +0x14
    AnimationEnvironment          *m_animationEnvironment;   // +0x18
    const TransformNameMap        *m_transformNameMap;  // +0x1c
    std::vector<SkeletalAnimation *> m_animations;      // +0x20
    SkeletalAnimation             *m_currentAnimation;  // +0x24
    int                            m_currentIndex;      // +0x28
};

#endif
