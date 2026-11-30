// PriorityBlendAnimation.cpp -- see PriorityBlendAnimation.h.
#include "PriorityBlendAnimation.h"
#include "PriorityBlendAnimationTemplate.h"

PriorityBlendAnimation::PriorityBlendAnimation(const PriorityBlendAnimationTemplate &animationTemplate, const TransformNameMap &transformNameMap,
                                               SkeletalAnimation *animation0, SkeletalAnimation *animation1, int primaryAnimationIndex)
    : BasePriorityBlendAnimation(&animationTemplate, transformNameMap), m_primaryAnimationIndex(primaryAnimationIndex)
{
    if (animation0)
        animation0->fetch();
    m_animationArray[0] = animation0;
    if (animation1)
        animation1->fetch();
    m_animationArray[1] = animation1;
}

PriorityBlendAnimation::~PriorityBlendAnimation()
{
    for (int i = 0; i < MAX_ANIMATION_COUNT; ++i)
        AnimationVariants::releaseAnimation(m_animationArray[i]);
}

int PriorityBlendAnimation::getAnimationCount() const { return MAX_ANIMATION_COUNT; }
const SkeletalAnimation *PriorityBlendAnimation::getAnimation(int index) const { return m_animationArray[index]; }
SkeletalAnimation *PriorityBlendAnimation::getAnimation(int index) { return m_animationArray[index]; }
const SkeletalAnimation *PriorityBlendAnimation::getPrimaryAnimation() const { return m_animationArray[m_primaryAnimationIndex]; }
SkeletalAnimation *PriorityBlendAnimation::getPrimaryAnimation() { return m_animationArray[m_primaryAnimationIndex]; }

bool PriorityBlendAnimation::doAlterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining)
{
    SkeletalAnimation *const primary = m_animationArray[m_primaryAnimationIndex];
    if (!primary)
        return false;

    deltaTimeRemaining = 0.0f;
    const bool primaryResult = primary->alterSingleCycle(deltaTime, replacementAnimation, deltaTimeRemaining);
    const float appliedToPrimary = deltaTime - deltaTimeRemaining;

    for (int animationIndex = 0; animationIndex < MAX_ANIMATION_COUNT; ++animationIndex)
    {
        if (animationIndex == m_primaryAnimationIndex)
            continue;

        float componentDeltaTime = appliedToPrimary;
        float previousComponentDeltaTime = componentDeltaTime + 1.0f;
        while (componentDeltaTime > 0.0f && componentDeltaTime < previousComponentDeltaTime && m_animationArray[animationIndex])
        {
            SkeletalAnimation *const component = m_animationArray[animationIndex];
            previousComponentDeltaTime = componentDeltaTime;
            SkeletalAnimation *componentReplacement = nullptr;
            const float altered = componentDeltaTime;
            if (!component->alterSingleCycle(altered, componentReplacement, componentDeltaTime))
            {
                if (componentReplacement)
                    componentReplacement->fetch();
                component->release();
                m_animationArray[animationIndex] = componentReplacement;
            }
        }
    }
    return primaryResult;
}
