// ZeroTranslationTransformModifier.h -- recomputes the joint-to-object transform from the parent transform and the animated rotation with the translation removed.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ZEROTRANSLATIONTRANSFORMMODIFIER_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ZEROTRANSLATIONTRANSFORMMODIFIER_H

#include "TransformModifier.h"

class ZeroTranslationTransformModifier : public TransformModifier
{
public:
    ZeroTranslationTransformModifier();
    virtual ~ZeroTranslationTransformModifier();
    // transform_l2o = transform_p2o * (transform_l2p with a zero translation); always true
    virtual bool modifyTransform(float elapsedTime, const Skeleton &skeleton, const CrcString &transformName, const Transform &transform_p2o, const Transform &transform_l2p,
                                 Transform &transform_l2o);
private:
    ZeroTranslationTransformModifier(const ZeroTranslationTransformModifier &);
    ZeroTranslationTransformModifier &operator=(const ZeroTranslationTransformModifier &);
};

#endif
