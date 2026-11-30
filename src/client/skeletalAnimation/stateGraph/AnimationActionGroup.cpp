// AnimationActionGroup.cpp -- see AnimationActionGroup.h.
#include "AnimationActionGroup.h"

bool AnimationActionGroup::LessNameComparator::operator()(const AnimationActionGroup *lhs, const AnimationActionGroup *rhs) const
{
    return lhs->getName() < rhs->getName();
}

bool AnimationActionGroup::LessNameComparator::operator()(const CrcLowerString &lhs, const AnimationActionGroup *rhs) const
{
    return lhs < rhs->getName();
}

bool AnimationActionGroup::LessNameComparator::operator()(const AnimationActionGroup *lhs, const CrcLowerString &rhs) const
{
    return lhs->getName() < rhs;
}

AnimationActionGroup::~AnimationActionGroup() {}
