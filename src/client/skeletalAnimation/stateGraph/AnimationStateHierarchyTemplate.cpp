// AnimationStateHierarchyTemplate.cpp -- see AnimationStateHierarchyTemplate.h.
#include "AnimationStateHierarchyTemplate.h"
#include "AnimationState.h"
#include "AnimationStateHierarchyTemplateList.h"
#include "AnimationStatePath.h"

#include <algorithm>

void AnimationStateHierarchyTemplate::release() const
{
    --m_referenceCount;
    if (m_referenceCount < 1)
    {
        AnimationStateHierarchyTemplateList::stopTracking(*this);
        delete this;                                                // vtable slot 8 (deleting destructor)
    }
}

// walk down from the root following path entries 1..length-1 (entry 0 is the root itself)
const AnimationState *AnimationStateHierarchyTemplate::getConstAnimationState(const AnimationStatePath &path) const
{
    const AnimationState *state = getConstRootAnimationState();
    const int pathLength = path.getPathLength();
    for (int i = 1; i < pathLength; ++i)
    {
        if (!state)
            return nullptr;
        state = state->getConstChildState(path.getState(i));
    }
    return state;
}

const AnimationState *AnimationStateHierarchyTemplate::getConstAnimationState(const AnimationStatePath &path, int partialPathLength) const
{
    const AnimationState *state = getConstRootAnimationState();
    const int pathLength = std::min(path.getPathLength(), partialPathLength);
    for (int i = 1; i < pathLength; ++i)
    {
        if (!state)
            return nullptr;
        state = state->getConstChildState(path.getState(i));
    }
    return state;
}

AnimationStateHierarchyTemplate::AnimationStateHierarchyTemplate(const CrcString &name)
    : m_name(name.getString(), name.getCrc()), m_referenceCount(0)
{
}

AnimationStateHierarchyTemplate::~AnimationStateHierarchyTemplate() {}
