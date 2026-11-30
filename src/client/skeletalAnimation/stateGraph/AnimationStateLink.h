// AnimationStateLink.h -- interface of a transition from a state to another state, optionally with a transition (link) animation.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONSTATELINK_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONSTATELINK_H

#include "CrcStrings.h"
#include "StateGraphCommon.h"

class AnimationStatePath;

class AnimationStateLink
{
public:
    virtual ~AnimationStateLink();

    virtual const AnimationStatePath &getDestinationPath() const = 0;
    virtual bool                      hasTransitionLogicalAnimation() const = 0;
    virtual const CrcLowerString     &getTransitionLogicalAnimationName() const = 0;
    virtual void                      addReferencedLogicalAnimationNames(CrcLowerStringSet &set) const = 0;

protected:
    AnimationStateLink() {}

private:
    AnimationStateLink(const AnimationStateLink &);
    AnimationStateLink &operator=(const AnimationStateLink &);
};

#endif
