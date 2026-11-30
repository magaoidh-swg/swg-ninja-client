// YawSkeletalAnimation.h -- plays one of three child animations depending on the "yaw_dir" environment int (negative = left, positive = right),
// cross fading between them with a TimedBlendSkeletalAnimation.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_YAWSKELETALANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_YAWSKELETALANIMATION_H

#include "AnimationVariantsCommon.h"

class TimedBlendSkeletalAnimation;
class YawSkeletalAnimationTemplate;

class YawSkeletalAnimation : public SkeletalAnimation
{
public:
    YawSkeletalAnimation(const YawSkeletalAnimationTemplate &animationTemplate, AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap);

    virtual bool alterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining);
    SWG_DECLARE_DELEGATES()

    SkeletalAnimation *getCurrentAnimationForTesting() const;

protected:
    virtual ~YawSkeletalAnimation();

private:
    void setupAnimation();

    SkeletalAnimation           *m_yawLeftAnimation;      // +0x10
    SkeletalAnimation           *m_yawRightAnimation;     // +0x14
    SkeletalAnimation           *m_noYawAnimation;        // +0x18
    TimedBlendSkeletalAnimation *m_currentAnimation;      // +0x1c
    SkeletalAnimation           *m_previousAnimation;     // +0x20
    const int                   *m_yawDirection;          // +0x24
};

#endif
