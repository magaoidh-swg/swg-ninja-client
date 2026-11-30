// AnimationState.h -- interface of one node of the state hierarchy.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONSTATE_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONSTATE_H

#include "AnimationStateNameId.h"
#include "CrcStrings.h"
#include "StateGraphCommon.h"

class AnimationAction;
class AnimationStateLink;
class AnimationStatePath;

class AnimationState
{
public:
    AnimationState() {}
    virtual ~AnimationState();

    virtual const AnimationStatePath &getStatePath() const = 0;
    virtual const AnimationStateNameId getStateNameId() const = 0;
    virtual const AnimationState     *getConstParentState() const = 0;
    virtual int                       getChildStateCount() const = 0;
    virtual const AnimationState     &getConstChildState(int index) const = 0;
    virtual bool                      lookupChildStateIndex(const AnimationStateNameId &childNameId, int &index) const = 0;
    virtual CrcString const          &getLogicalAnimationName() const = 0;
    virtual int                       getLinkCount() const = 0;
    virtual const AnimationStateLink &getConstLink(int index) const = 0;
    virtual int                       getActionCount() const = 0;
    virtual const AnimationAction    &getConstAction(int index) const = 0;
    virtual int                       getGrantedActionGroupCount() const = 0;
    virtual int                       getGrantedActionGroupIndex(int index) const = 0;
    virtual int                       getDeniedActionGroupCount() const = 0;
    virtual int                       getDeniedActionGroupIndex(int index) const = 0;
    virtual void                      addReferencedLogicalAnimationNames(CrcLowerStringSet &set) const = 0;

    const AnimationState     *getConstChildState(const AnimationStateNameId &childStateId) const;
    const AnimationStateLink *getConstLink(const AnimationStatePath &path, int pathLengthToConsider) const;
    const AnimationAction    *getConstActionByName(const CrcLowerString &actionName) const;

private:
    AnimationState(const AnimationState &);
    AnimationState &operator=(const AnimationState &);
};

#endif
