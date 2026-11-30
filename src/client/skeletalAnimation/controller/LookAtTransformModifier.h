// LookAtTransformModifier.h -- turns a joint (the head) toward the look-at target of the appearance by a yaw rotation, limited by the maximum head turn speed and the
// yaw clamp; a master / slave pair (neck and head) shares the correction 40% / 60%.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_LOOKATTRANSFORMMODIFIER_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_LOOKATTRANSFORMMODIFIER_H

#include "TransformModifier.h"

class Camera;
class SkeletalAppearance2;

class LookAtTransformModifier : public TransformModifier
{
public:
    typedef const Camera *(*GetCameraFunction)();
    typedef bool (*AllowLookAtTargetFunction)(const SkeletalAppearance2 &lookerAppearance);

    static void install();
    static void remove();
    static bool isInstalled();
    static void setGetCameraFunction(GetCameraFunction function);
    static void setAllowLookAtTargetFunction(AllowLookAtTargetFunction function);
    static void setDisableModifier(bool disable);                   // the DebugFlags variable
    // the constants computed by install (test support)
    static float getYawClampMax();
    static float getYawClampMin();
    static float getMaxHeadTurnSpeed();

    LookAtTransformModifier();
    virtual ~LookAtTransformModifier();
    virtual bool modifyTransform(float elapsedTime, const Skeleton &skeleton, const CrcString &transformName, const Transform &transform_p2o, const Transform &transform_l2p,
                                 Transform &transform_l2o);
    void                     setMaster(LookAtTransformModifier *master) { m_master = master; }
    LookAtTransformModifier *getMaster() const { return m_master; }
    float                    getTotalYawCorrectionForTesting() const { return m_totalYawCorrection; }
    void                     setTotalYawCorrectionForTesting(float value) { m_totalYawCorrection = value; }
    void                     setEvaluateFrameNumberForTesting(int frame) { m_evaluateFrameNumber = frame; }

private:
    LookAtTransformModifier(const LookAtTransformModifier &);
    LookAtTransformModifier &operator=(const LookAtTransformModifier &);

    double getSlaveYawRotation() const;
    double calculateTotalYawCorrection(float elapsedTime, const Skeleton &skeleton, const Transform &transform_l2o) const;

    LookAtTransformModifier *m_master;          // +4
    int                      m_evaluateFrameNumber;   // +8
    float                    m_totalYawCorrection;    // +0xc
};

#endif
