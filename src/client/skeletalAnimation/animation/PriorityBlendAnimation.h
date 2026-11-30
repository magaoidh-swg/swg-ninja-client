// PriorityBlendAnimation.h -- BasePriorityBlendAnimation over exactly two component animations (one of them the "primary" animation that drives the time).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_PRIORITYBLENDANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_PRIORITYBLENDANIMATION_H

#include "BasePriorityBlendAnimation.h"

class PriorityBlendAnimationTemplate;

class PriorityBlendAnimation : public BasePriorityBlendAnimation
{
public:
    enum { MAX_ANIMATION_COUNT = 2 };

    PriorityBlendAnimation(const PriorityBlendAnimationTemplate &animationTemplate, const TransformNameMap &transformNameMap,
                           SkeletalAnimation *animation0, SkeletalAnimation *animation1, int primaryAnimationIndex);

protected:
    virtual ~PriorityBlendAnimation();

    virtual int                      getAnimationCount() const;
    virtual const SkeletalAnimation *getAnimation(int index) const;
    virtual SkeletalAnimation       *getAnimation(int index);
    virtual const SkeletalAnimation *getPrimaryAnimation() const;
    virtual SkeletalAnimation       *getPrimaryAnimation();
    virtual bool                     doAlterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining);

private:
    int                m_primaryAnimationIndex;   // +0x18
    SkeletalAnimation *m_animationArray[MAX_ANIMATION_COUNT];   // +0x1c
};

#endif
