// SseMath.h -- CPU feature probe + position/normal skinning helpers used by the software skinner.
#ifndef SWG_SHARED_MATH_SSEMATH_H
#define SWG_SHARED_MATH_SSEMATH_H

#include "Vector.h"
#include "Transform.h"

class SseMath
{
public:
    static bool canDoSseMath();

    // (transform * (vector,1)) * scale
    static Vector rotateTranslateScale_l2p(const Transform &transform, const Vector &vector, float scale);
    // (rotation part of transform * vector) * scale
    static Vector rotateScale_l2p(const Transform &transform, const Vector &vector, float scale);
    static void skinPositionNormal_l2p(const Transform &transform, const Vector &position, const Vector &normal, float scale, Vector &destPosition, Vector &destNormal);
    // accumulates into dest
    static void skinPositionNormalAdd_l2p(const Transform &transform, const Vector &position, const Vector &normal, float scale, Vector &destPosition, Vector &destNormal);
};

#endif
