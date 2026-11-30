// RiderSpineTransformModifier.cpp -- see RiderSpineTransformModifier.h.
#include "RiderSpineTransformModifier.h"

RiderSpineTransformModifier::RiderSpineTransformModifier(const Vector &alignedTargetDirection_l) : AlignmentTransformModifier(alignedTargetDirection_l)
{
}

RiderSpineTransformModifier::~RiderSpineTransformModifier()
{
}

Vector RiderSpineTransformModifier::getCurrentTargetDirection_w() const
{
    return Vector::unitY;                                                           // the terrain up direction is always +Y in world space
}
