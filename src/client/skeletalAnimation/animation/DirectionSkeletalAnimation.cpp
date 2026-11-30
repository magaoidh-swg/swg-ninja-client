// DirectionSkeletalAnimation.cpp -- see DirectionSkeletalAnimation.h.
#include "DirectionSkeletalAnimation.h"
#include "ControlledBlendSkeletalAnimation.h"
#include "DirectionSkeletalAnimationTemplate.h"
#include "MathCommon.h"
#include <cmath>

namespace
{
    // pi is SharedMath::PI (the client reads its own copy of the float)
    const float kTwoPi = SharedMath::PI + SharedMath::PI;
    const float kMaxRotationVelocity = (kTwoPi + kTwoPi);                                        // fadd st0,st0
    const float kNegativeWrapAroundThreshold = (SharedMath::PI * 0.0055555556900799274f) * -165.0f;
}

float DirectionSkeletalAnimation::getMaxRotationVelocity() { return kMaxRotationVelocity; }
float DirectionSkeletalAnimation::getNegativeWrapAroundThreshold() { return kNegativeWrapAroundThreshold; }

DirectionSkeletalAnimation::DirectionSkeletalAnimation(const DirectionSkeletalAnimationTemplate &animationTemplate, AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap)
    : SkeletalAnimation(&animationTemplate),
      m_animationEnvironment(&animationEnvironment),
      m_transformNameMap(&transformNameMap),
      m_animations(ANIMATION_COUNT, nullptr),
      m_currentAnimation(new ControlledBlendSkeletalAnimation(true, ControlledBlendSkeletalAnimation::BE_anchoredBlend)),
      m_targetDirection(&animationEnvironment.getVector(AnimationEnvironmentNames::targetDirection())),
      m_firstNonNullIndex(-1),
      m_currentTheta(0.0f)
{
    m_currentAnimation->fetch();
    for (int i = 0; i < ANIMATION_COUNT; ++i)
    {
        const SkeletalAnimationTemplate *const directionTemplate = animationTemplate.fetchDirectionalAnimationTemplate(i);
        if (directionTemplate)
        {
            m_animations[static_cast<size_t>(i)] = directionTemplate->fetchSkeletalAnimation(*m_animationEnvironment, *m_transformNameMap);
            directionTemplate->release();
        }
    }
    findFirstNonNullAnimationIndex();
}

DirectionSkeletalAnimation::~DirectionSkeletalAnimation()
{
    m_currentAnimation->release();
    m_currentAnimation = nullptr;
    for (size_t i = 0; i < m_animations.size(); ++i)
        if (m_animations[i])
            m_animations[i]->release();
}

void DirectionSkeletalAnimation::findFirstNonNullAnimationIndex()
{
    m_firstNonNullIndex = -1;
    for (int i = 0; i < ANIMATION_COUNT; ++i)
        if (m_animations[static_cast<size_t>(i)])
        {
            m_firstNonNullIndex = i;
            return;
        }
}

// move the current angle towards the target angle (atan2(x, z) of the target direction, wrapped to positive below -165 degrees)
// by at most 4 pi radians per second
void DirectionSkeletalAnimation::calculateCurrentDirection(float deltaTime)
{
    double targetTheta = std::atan2(static_cast<double>(m_targetDirection->x), static_cast<double>(m_targetDirection->z));
    if (targetTheta < static_cast<double>(kNegativeWrapAroundThreshold))
        targetTheta = static_cast<double>(SharedMath::PI) + static_cast<double>(SharedMath::PI) + targetTheta;

    const double step = static_cast<double>(kMaxRotationVelocity) * static_cast<double>(deltaTime);
    if (targetTheta < static_cast<double>(m_currentTheta))
    {
        // max(current - step, target)
        const double candidate = static_cast<double>(m_currentTheta) - step;
        m_currentTheta = targetTheta <= candidate ? static_cast<float>(candidate) : static_cast<float>(targetTheta);
    }
    else
    {
        // min(current + step, target)
        const float candidate = static_cast<float>(step + static_cast<double>(m_currentTheta));
        m_currentTheta = static_cast<double>(candidate) <= targetTheta ? candidate : static_cast<float>(targetTheta);
    }
}

void DirectionSkeletalAnimation::setupCurrentAnimation(float deltaTime)
{
    const DirectionSkeletalAnimationTemplate &ourTemplate = *static_cast<const DirectionSkeletalAnimationTemplate *>(getSkeletalAnimationTemplate());
    calculateCurrentDirection(deltaTime);

    int index1 = -1;
    int index2 = -1;
    float blendFactor = 0.0f;
    ourTemplate.getClosestAvailableEncodedDirections(m_currentTheta, index1, index2, blendFactor);

    SkeletalAnimation *const animation1 = index1 < 0 ? nullptr : m_animations[static_cast<size_t>(index1)];
    SkeletalAnimation *const animation2 = index2 < 0 ? nullptr : m_animations[static_cast<size_t>(index2)];
    m_currentAnimation->setAnimation1(animation1);
    m_currentAnimation->setAnimation2(animation2);
    m_currentAnimation->setBlendFactor(blendFactor);
}

bool DirectionSkeletalAnimation::alterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining)
{
    if (m_firstNonNullIndex == -1)
    {
        deltaTimeRemaining = 0.0f;
        return false;
    }

    SkeletalAnimation *const first = m_animations[static_cast<size_t>(m_firstNonNullIndex)];
    SkeletalAnimation *localReplacement = nullptr;
    if (!first->alterSingleCycle(deltaTime, localReplacement, deltaTimeRemaining))
    {
        if (localReplacement)
            localReplacement->fetch();
        first->release();
        m_animations[static_cast<size_t>(m_firstNonNullIndex)] = localReplacement;
        findFirstNonNullAnimationIndex();
    }

    for (int i = m_firstNonNullIndex + 1; i < ANIMATION_COUNT; ++i)
    {
        SkeletalAnimation *const animation = m_animations[static_cast<size_t>(i)];
        if (!animation)
            continue;
        float alternateRemaining = 0.0f;
        if (!animation->alterSingleCycle(deltaTime, localReplacement, alternateRemaining))
        {
            if (localReplacement)
                localReplacement->fetch();
            animation->release();
            m_animations[static_cast<size_t>(i)] = localReplacement;
        }
        // all animations must be allowed to cycle when one expires: the maximum remaining time wins
        if (deltaTimeRemaining < alternateRemaining)
            deltaTimeRemaining = alternateRemaining;
    }

    setupCurrentAnimation(deltaTime);
    replacementAnimation = nullptr;
    return true;
}

void DirectionSkeletalAnimation::startNewCycle()
{
    for (int i = 0; i < ANIMATION_COUNT; ++i)
        if (SkeletalAnimation *const animation = m_animations[static_cast<size_t>(i)])
            animation->startNewCycle();
}

int DirectionSkeletalAnimation::getTransformCount() const { return m_transformNameMap->getTransformCount(); }

SWG_DELEGATE_EVALUATE(DirectionSkeletalAnimation, m_currentAnimation)
SWG_DELEGATE_TRANSFORMPRIORITY(DirectionSkeletalAnimation, m_currentAnimation)
SWG_DELEGATE_LOCOMOTIONPRIORITY(DirectionSkeletalAnimation, m_currentAnimation)
SWG_DELEGATE_SCALEDLOCOMOTION(DirectionSkeletalAnimation, m_currentAnimation)
SWG_DELEGATE_CYCLEDISTANCE(DirectionSkeletalAnimation, m_currentAnimation)
SWG_DELEGATE_FRAMECOUNT(DirectionSkeletalAnimation, m_currentAnimation)
SWG_DELEGATE_RECORDEDFPS(DirectionSkeletalAnimation, m_currentAnimation)
SWG_DELEGATE_SETPLAYBACKFPS(DirectionSkeletalAnimation, m_currentAnimation)
SWG_DELEGATE_PLAYBACKFPS(DirectionSkeletalAnimation, m_currentAnimation)
SWG_DELEGATE_MESSAGECOUNT(DirectionSkeletalAnimation, m_currentAnimation)
SWG_DELEGATE_MESSAGENAME(DirectionSkeletalAnimation, m_currentAnimation)
SWG_DELEGATE_SIGNALED(DirectionSkeletalAnimation, m_currentAnimation)

SkeletalAnimation *DirectionSkeletalAnimation::resolveSkeletalAnimation()
{
    setupCurrentAnimation(0.0f);
    return m_currentAnimation;
}
