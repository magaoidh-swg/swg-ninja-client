// AnimationAction.cpp -- see AnimationAction.h.
#include "AnimationAction.h"

#include <cstring>

bool AnimationAction::LessNameCrcOrderPointerComparator::operator()(const AnimationAction *lhs, const AnimationAction *rhs) const
{
    return lhs->getName() < rhs->getName();
}

bool AnimationAction::LessNameCrcOrderPointerComparator::operator()(const CrcLowerString &lhs, const AnimationAction *rhs) const
{
    return lhs < rhs->getName();
}

bool AnimationAction::LessNameCrcOrderPointerComparator::operator()(const AnimationAction *lhs, const CrcLowerString &rhs) const
{
    return lhs->getName() < rhs;
}

// strcmp(lhs name, rhs name) < 0
bool AnimationAction::LessNameAbcOrderPointerComparator::operator()(const AnimationAction *lhs, const AnimationAction *rhs) const
{
    return std::strcmp(lhs->getName().getString(), rhs->getName().getString()) < 0;
}

AnimationAction::~AnimationAction() {}
