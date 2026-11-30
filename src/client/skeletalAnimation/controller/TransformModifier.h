// TransformModifier.h -- abstract base of the skeleton transform modifiers (LookAt, TargetPitch, ZeroTranslation, Alignment, RiderSpine ...): a modifier changes the
// joint-to-object transform of one joint after the animation pose has been evaluated.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_TRANSFORMMODIFIER_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_TRANSFORMMODIFIER_H

#include "CrcStrings.h"
#include "Transform.h"

class Skeleton;

class TransformModifier
{
public:
    virtual ~TransformModifier();
    // Returns true when transform_l2o was modified.  transform_p2o is the parent-to-object transform, transform_l2p the animated local-to-parent transform.
    virtual bool modifyTransform(float elapsedTime, const Skeleton &skeleton, const CrcString &transformName, const Transform &transform_p2o, const Transform &transform_l2p,
                                 Transform &transform_l2o) = 0;
protected:
    TransformModifier();
private:
    TransformModifier(const TransformModifier &);
    TransformModifier &operator=(const TransformModifier &);
};

#endif
