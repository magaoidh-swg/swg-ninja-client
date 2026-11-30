// ZeroTranslationTransformModifier.cpp -- see ZeroTranslationTransformModifier.h.
#include "ZeroTranslationTransformModifier.h"

ZeroTranslationTransformModifier::ZeroTranslationTransformModifier() : TransformModifier() {}
ZeroTranslationTransformModifier::~ZeroTranslationTransformModifier() {}

bool ZeroTranslationTransformModifier::modifyTransform(float, const Skeleton &, const CrcString &, const Transform &transform_p2o, const Transform &transform_l2p, Transform &transform_l2o)
{
    Transform zeroTranslation_l2p = transform_l2p;
    zeroTranslation_l2p.matrix[0][3] = 0.0f;
    zeroTranslation_l2p.matrix[1][3] = 0.0f;
    zeroTranslation_l2p.matrix[2][3] = 0.0f;
    transform_l2o.multiply(transform_p2o, zeroTranslation_l2p);
    return true;
}
