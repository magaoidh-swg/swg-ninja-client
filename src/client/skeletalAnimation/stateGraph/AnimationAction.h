// AnimationAction.h -- interface of an action: a named request that plays a logical animation when triggered in a state.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONACTION_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONACTION_H

#include "CrcStrings.h"
#include "StateGraphCommon.h"

class AnimationEnvironment;

class AnimationAction
{
public:
    struct LessNameCrcOrderPointerComparator
    {
        bool operator()(const AnimationAction *lhs, const AnimationAction *rhs) const;
        bool operator()(const CrcLowerString &lhs, const AnimationAction *rhs) const;
        bool operator()(const AnimationAction *lhs, const CrcLowerString &rhs) const;
    };

    struct LessNameAbcOrderPointerComparator
    {
        bool operator()(const AnimationAction *lhs, const AnimationAction *rhs) const;
    };

    virtual ~AnimationAction();

    virtual const CrcLowerString &getName() const = 0;
    virtual const CrcLowerString &getLogicalAnimationName(const AnimationEnvironment &animationEnvironment) const = 0;
    virtual bool                  shouldHideHeldItem(const AnimationEnvironment &animationEnvironment) const = 0;
    virtual bool                  shouldApplyAnimationAsAdd(const AnimationEnvironment &animationEnvironment) const = 0;
    virtual void                  addReferencedLogicalAnimationNames(CrcLowerStringSet &set) const = 0;

protected:
    AnimationAction() {}

private:
    AnimationAction(const AnimationAction &);
    AnimationAction &operator=(const AnimationAction &);
};

#endif
