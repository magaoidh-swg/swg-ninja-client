// YawSkeletalAnimation.cpp -- see YawSkeletalAnimation.h.
#include "YawSkeletalAnimation.h"
#include "TimedBlendSkeletalAnimation.h"
#include "YawSkeletalAnimationTemplate.h"

YawSkeletalAnimation::YawSkeletalAnimation(const YawSkeletalAnimationTemplate &animationTemplate, AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap)
    : SkeletalAnimation(&animationTemplate),
      m_yawLeftAnimation(AnimationVariants::fetchAnimationFromTemplate(animationTemplate.fetchYawLeftAnimationTemplate(), animationEnvironment, transformNameMap)),
      m_yawRightAnimation(AnimationVariants::fetchAnimationFromTemplate(animationTemplate.fetchYawRightAnimationTemplate(), animationEnvironment, transformNameMap)),
      m_noYawAnimation(AnimationVariants::fetchAnimationFromTemplate(animationTemplate.fetchNoYawAnimationTemplate(), animationEnvironment, transformNameMap)),
      m_currentAnimation(new TimedBlendSkeletalAnimation(m_noYawAnimation, m_noYawAnimation, 0.25f, TimedBlendSkeletalAnimation::TP_continueRunning)),
      m_previousAnimation(nullptr),
      m_yawDirection(&animationEnvironment.getInt(AnimationEnvironmentNames::yawDirection()))
{
    m_currentAnimation->fetch();
}

YawSkeletalAnimation::~YawSkeletalAnimation()
{
    AnimationVariants::releaseAnimation(m_yawLeftAnimation);
    AnimationVariants::releaseAnimation(m_yawRightAnimation);
    AnimationVariants::releaseAnimation(m_noYawAnimation);
    m_currentAnimation->release();
    m_currentAnimation = nullptr;
    m_previousAnimation = nullptr;
}

// left when yaw < 0 (and a left animation exists), right when yaw > 0 (and a right animation exists), else the none animation
// the blend target only changes when the choice differs from the previous one
void YawSkeletalAnimation::setupAnimation()
{
    SkeletalAnimation *choice = nullptr;
    bool haveChoice = false;
    if (*m_yawDirection < 0 && (choice = m_yawLeftAnimation) != nullptr)
        haveChoice = true;
    else if (*m_yawDirection > 0 && (choice = m_yawRightAnimation) != nullptr)
        haveChoice = true;
    else if ((choice = m_noYawAnimation) != nullptr)
        haveChoice = true;

    if (haveChoice && choice != m_previousAnimation)
    {
        choice->startNewCycle();
        m_currentAnimation->setNewBlendTarget(choice, 0.3f);
        m_previousAnimation = choice;
    }
}

bool YawSkeletalAnimation::alterSingleCycle(float deltaTime, SkeletalAnimation *&, float &deltaTimeRemaining)
{
    setupAnimation();
    SkeletalAnimation *ignoredReplacement = nullptr;
    m_currentAnimation->alterSingleCycle(deltaTime, ignoredReplacement, deltaTimeRemaining);
    return true;
}

SkeletalAnimation *YawSkeletalAnimation::getCurrentAnimationForTesting() const { return m_currentAnimation; }

SWG_DELEGATE_ALL(YawSkeletalAnimation, m_currentAnimation)
