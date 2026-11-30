// AlignmentTransformModifier.h -- abstract modifier that rotates a joint so that a joint-space direction points at a world-space target direction (derived by the
// rider spine modifier of the clientGame library).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ALIGNMENTTRANSFORMMODIFIER_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ALIGNMENTTRANSFORMMODIFIER_H

#include "TransformModifier.h"
#include "Vector.h"

class AlignmentTransformModifier : public TransformModifier
{
public:
    explicit AlignmentTransformModifier(const Vector &alignedTargetDirection_l);
    virtual ~AlignmentTransformModifier();
    virtual bool modifyTransform(float elapsedTime, const Skeleton &skeleton, const CrcString &transformName, const Transform &transform_p2o, const Transform &transform_l2p,
                                 Transform &transform_l2o);
    virtual Vector getCurrentTargetDirection_w() const = 0;                            // vtable slot 2

    Vector getAlignedTargetDirection_l() const;
    void   setAlignedTargetDirection_l(const Vector &alignedTargetDirection_l);
    float  getCosAlignmentTolerance() const { return m_cosAlignmentTolerance; }

private:
    AlignmentTransformModifier(const AlignmentTransformModifier &);
    AlignmentTransformModifier &operator=(const AlignmentTransformModifier &);

    Vector m_alignedTargetDirection_l;     // +4
    float  m_cosAlignmentTolerance;        // +0x10
};

#endif
