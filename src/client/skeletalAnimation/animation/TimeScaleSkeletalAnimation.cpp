// TimeScaleSkeletalAnimation.cpp -- see TimeScaleSkeletalAnimation.h.
#include "TimeScaleSkeletalAnimation.h"
#include "TimeScaleSkeletalAnimationTemplate.h"

TimeScaleSkeletalAnimation::TimeScaleSkeletalAnimation(const TimeScaleSkeletalAnimationTemplate *animationTemplate, SkeletalAnimation *childAnimation)
    : SkeletalAnimation(animationTemplate), m_childAnimation(childAnimation)
{
    m_childAnimation->fetch();
}

TimeScaleSkeletalAnimation::~TimeScaleSkeletalAnimation()
{
    AnimationVariants::releaseAnimation(m_childAnimation);
}

const TimeScaleSkeletalAnimationTemplate &TimeScaleSkeletalAnimation::getOurTemplate() const
{
    return *static_cast<const TimeScaleSkeletalAnimationTemplate *>(getSkeletalAnimationTemplate());
}

bool TimeScaleSkeletalAnimation::alterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining)
{
    const TimeScaleSkeletalAnimationTemplate &ourTemplate = getOurTemplate();
    float scaledRemaining = 0.0f;
    const bool result = m_childAnimation->alterSingleCycle(ourTemplate.getFrameRateMultiplier() * deltaTime, replacementAnimation, scaledRemaining);
    deltaTimeRemaining = ourTemplate.getInverseFrameRateMultiplier() * scaledRemaining;
    return result;
}

SWG_DELEGATE_ALL(TimeScaleSkeletalAnimation, m_childAnimation)
