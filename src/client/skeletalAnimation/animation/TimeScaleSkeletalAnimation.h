// TimeScaleSkeletalAnimation.h -- plays a child animation with the elapsed time multiplied by the template's frame rate multiplier.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_TIMESCALESKELETALANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_TIMESCALESKELETALANIMATION_H

#include "AnimationVariantsCommon.h"

class TimeScaleSkeletalAnimationTemplate;

class TimeScaleSkeletalAnimation : public SkeletalAnimation
{
public:
    TimeScaleSkeletalAnimation(const TimeScaleSkeletalAnimationTemplate *animationTemplate, SkeletalAnimation *childAnimation);

    virtual bool alterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining);
    SWG_DECLARE_DELEGATES()

protected:
    virtual ~TimeScaleSkeletalAnimation();

private:
    const TimeScaleSkeletalAnimationTemplate &getOurTemplate() const;

    SkeletalAnimation *m_childAnimation;      // +0x10
};

#endif
