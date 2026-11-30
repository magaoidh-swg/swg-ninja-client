// AnimationState.cpp -- see AnimationState.h.
#include "AnimationState.h"
#include "AnimationAction.h"
#include "AnimationStateLink.h"
#include "AnimationStatePath.h"

AnimationState::~AnimationState() {}

// lookupChildStateIndex (slot 6), then getConstChildState(index) (slot 5)
const AnimationState *AnimationState::getConstChildState(const AnimationStateNameId &childStateId) const
{
    int childStateIndex = -1;
    if (lookupChildStateIndex(childStateId, childStateIndex))
        return &getConstChildState(childStateIndex);
    return nullptr;
}

// the first link whose destination path equals the first pathLengthToConsider entries of `path`
const AnimationStateLink *AnimationState::getConstLink(const AnimationStatePath &path, int pathLengthToConsider) const
{
    const int linkCount = getLinkCount();
    for (int i = 0; i < linkCount; ++i)
    {
        const AnimationStateLink &link = getConstLink(i);
        if (link.getDestinationPath().isEqualTo(path, pathLengthToConsider))
            return &link;
    }
    return nullptr;
}

// linear search of the state's own (non-group) actions by name (CrcString::operator==)
const AnimationAction *AnimationState::getConstActionByName(const CrcLowerString &actionName) const
{
    const int actionCount = getActionCount();
    for (int i = 0; i < actionCount; ++i)
    {
        const AnimationAction &action = getConstAction(i);
        if (action.getName() == actionName)
            return &action;
    }
    return nullptr;
}
