// TargetPitchTransformModifier.h -- pitches a joint (the weapon arm / spine) toward the target of the appearance while the actor is in the "combat" animation state.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_TARGETPITCHTRANSFORMMODIFIER_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_TARGETPITCHTRANSFORMMODIFIER_H

#include "AnimationStateNameId.h"
#include "TransformModifier.h"

class Camera;

class TargetPitchTransformModifier : public TransformModifier
{
public:
    typedef const Camera *(*GetCameraFunction)();

    static void install();
    static void remove();
    static bool isInstalled();
    static void setGetCameraFunction(GetCameraFunction function);
    static void setDisableModifier(bool disable);
    static float getPitchClampMax();
    static float getPitchClampMin();
    static AnimationStateNameId getCombatStateId();

    TargetPitchTransformModifier();
    virtual ~TargetPitchTransformModifier();
    virtual bool modifyTransform(float elapsedTime, const Skeleton &skeleton, const CrcString &transformName, const Transform &transform_p2o, const Transform &transform_l2p,
                                 Transform &transform_l2o);
private:
    TargetPitchTransformModifier(const TargetPitchTransformModifier &);
    TargetPitchTransformModifier &operator=(const TargetPitchTransformModifier &);
};

#endif
