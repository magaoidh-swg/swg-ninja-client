// LookAtTransformModifier.cpp -- see LookAtTransformModifier.h.
#include "LookAtTransformModifier.h"
#include "AnimationControllerHooks.h"
#include "ConfigClientSkeletalAnimation.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "MathCommon.h"
#include "Object.h"
#include "Os.h"
#include <algorithm>
#include <cmath>

namespace
{
    // the float constants of the original (x87 products stored to float)
    // pi (the float) is SharedMath::PI; pi * (1/180), the float the client keeps, is SharedMath::PI_OVER_180
    const float kTwoPi = SharedMath::PI + SharedMath::PI;
    const float kWrapAroundHalfAngle = static_cast<float>(static_cast<double>(SharedMath::PI_OVER_180) * 20.0);
    const float kWrapRightMax = static_cast<float>(static_cast<double>(kWrapAroundHalfAngle) + static_cast<double>(SharedMath::PI));
    const float kWrapLeftMin = static_cast<float>(-static_cast<double>(SharedMath::PI) - static_cast<double>(kWrapAroundHalfAngle));
    const float kMasterFraction = 0.4f;
    const float kSlaveFraction = 0.6f;

    bool s_installed = false;
    bool s_disableModifier = false;
    float s_yawClampMax = 0.0f;
    float s_yawClampMin = 0.0f;
    float s_maxHeadTurnSpeed = 0.0f;
    LookAtTransformModifier::GetCameraFunction s_getCameraFunction = nullptr;
    LookAtTransformModifier::AllowLookAtTargetFunction s_allowLookAtTargetFunction = nullptr;
}

void LookAtTransformModifier::install()
{
    const double yawClampDegrees = static_cast<double>(ConfigClientSkeletalAnimation::getLookAtYawClampDegrees());
    s_yawClampMax = static_cast<float>(yawClampDegrees * static_cast<double>(SharedMath::PI_OVER_180));
    s_yawClampMin = static_cast<float>(-(yawClampDegrees * static_cast<double>(SharedMath::PI_OVER_180)));
    if (s_yawClampMax < s_yawClampMin)
        std::swap(s_yawClampMax, s_yawClampMin);
    s_maxHeadTurnSpeed = static_cast<float>(static_cast<double>(ConfigClientSkeletalAnimation::getMaxHeadTurnSpeed()) * static_cast<double>(SharedMath::PI_OVER_180));
    DebugFlags::registerFlag(s_disableModifier, "ClientSkeletalAnimation/LookAtModifier", "disableModifier");
    s_installed = true;
    ExitChain::add(LookAtTransformModifier::remove, "LookAtTransformModifier");
}

void LookAtTransformModifier::remove()
{
    DebugFlags::unregisterFlag(s_disableModifier);
    s_installed = false;
}

bool LookAtTransformModifier::isInstalled() { return s_installed; }
void LookAtTransformModifier::setGetCameraFunction(GetCameraFunction function) { s_getCameraFunction = function; }
void LookAtTransformModifier::setAllowLookAtTargetFunction(AllowLookAtTargetFunction function) { s_allowLookAtTargetFunction = function; }
void LookAtTransformModifier::setDisableModifier(bool disable) { s_disableModifier = disable; }
float LookAtTransformModifier::getYawClampMax() { return s_yawClampMax; }
float LookAtTransformModifier::getYawClampMin() { return s_yawClampMin; }
float LookAtTransformModifier::getMaxHeadTurnSpeed() { return s_maxHeadTurnSpeed; }

LookAtTransformModifier::LookAtTransformModifier() : TransformModifier(), m_master(nullptr), m_evaluateFrameNumber(-1), m_totalYawCorrection(0.0f) {}

LookAtTransformModifier::~LookAtTransformModifier() {}

bool LookAtTransformModifier::modifyTransform(float elapsedTime, const Skeleton &skeleton, const CrcString &, const Transform &, const Transform &, Transform &transform_l2o)
{
    if (s_disableModifier)
        return false;

    double yawAngle;
    if (m_master == nullptr)
    {
        const int currentFrameNumber = Os::getNumberOfUpdates();
        if (currentFrameNumber == m_evaluateFrameNumber)
            yawAngle = static_cast<double>(kMasterFraction) * static_cast<double>(m_totalYawCorrection);
        else
        {
            const double newYawCorrection = calculateTotalYawCorrection(elapsedTime, skeleton, transform_l2o);
            m_totalYawCorrection = static_cast<float>(newYawCorrection);
            yawAngle = newYawCorrection * static_cast<double>(kMasterFraction);       // the unrounded x87 value times 0.4
            m_evaluateFrameNumber = currentFrameNumber;
        }
    }
    else
        yawAngle = m_master->getSlaveYawRotation();

    const float oldX = transform_l2o.matrix[0][3];
    const float oldY = transform_l2o.matrix[1][3];
    const float oldZ = transform_l2o.matrix[2][3];
    transform_l2o.yaw_l(static_cast<float>(yawAngle));
    transform_l2o.matrix[0][3] = oldX;
    transform_l2o.matrix[1][3] = oldY;
    transform_l2o.matrix[2][3] = oldZ;
    return true;
}

double LookAtTransformModifier::getSlaveYawRotation() const
{
    return static_cast<double>(kSlaveFraction) * static_cast<double>(m_totalYawCorrection);
}

// the new total correction (already limited by the head turn speed), 0 when there is nothing to look at
double LookAtTransformModifier::calculateTotalYawCorrection(float elapsedTime, const Skeleton &skeleton, const Transform &transform_l2o) const
{
    SkeletalAppearance2 *const appearance = AnimationControllerHooks::getSkeletonAppearance(skeleton);
    if (!appearance)
        return 0.0;
    Object *const owner = AnimationControllerHooks::getAppearanceOwner(*appearance);
    if (!owner)
        return 0.0;

    Vector targetPosition_w(0.0f, 0.0f, 0.0f);
    Object *const targetObject = AnimationControllerHooks::getAppearanceTargetObject(*appearance);
    if (targetObject == nullptr || targetObject == owner)
    {
        if (!AnimationControllerHooks::getAppearanceTargetPosition_w(*appearance, targetPosition_w))
            return 0.0;
    }
    else
        targetPosition_w = targetObject->getAppearanceSphereCenter_w();

    if (s_allowLookAtTargetFunction && !(*s_allowLookAtTargetFunction)(*appearance))
        return 0.0;

    // the target in the frame of the joint.  The three differences stay on the x87 stack (never rounded to float) and every component is
    // summed as (dz * m[2][c] + dy * m[1][c]) + dx * m[0][c] before the single fstp to float.
    const Vector targetPosition_o = owner->getTransform_o2w().rotateTranslate_p2l(targetPosition_w);
    const double dx = static_cast<double>(targetPosition_o.x) - static_cast<double>(transform_l2o.matrix[0][3]);
    const double dy = static_cast<double>(targetPosition_o.y) - static_cast<double>(transform_l2o.matrix[1][3]);
    const double dz = static_cast<double>(targetPosition_o.z) - static_cast<double>(transform_l2o.matrix[2][3]);
    const float (*m)[4] = transform_l2o.matrix;
    Vector direction;
    direction.x = static_cast<float>((dz * m[2][0] + dy * m[1][0]) + dx * m[0][0]);
    direction.y = static_cast<float>((dz * m[2][1] + dy * m[1][1]) + dx * m[0][1]);
    direction.z = static_cast<float>((dz * m[2][2] + dy * m[1][2]) + dx * m[0][2]);
    if (!direction.normalize())
        return 0.0;

    double targetYaw = std::atan2(static_cast<double>(direction.x), static_cast<double>(direction.z));        // fpatan
    const bool totalYawNonNegative = 0.0f <= m_totalYawCorrection;
    if (0.0 <= targetYaw)
    {
        if (!totalYawNonNegative)
        {
            const double wrapped = targetYaw - static_cast<double>(kTwoPi);
            if (static_cast<double>(kWrapLeftMin) <= wrapped)
                targetYaw = static_cast<double>(static_cast<float>(wrapped));
        }
    }
    else if (totalYawNonNegative)
    {
        const double wrapped = static_cast<double>(kTwoPi) + targetYaw;
        if (wrapped <= static_cast<double>(kWrapRightMax))
            targetYaw = static_cast<double>(static_cast<float>(wrapped));
    }

    if (static_cast<double>(s_yawClampMin) <= targetYaw)
    {
        if (static_cast<double>(s_yawClampMax) < targetYaw)
            targetYaw = static_cast<double>(s_yawClampMax);
    }
    else
        targetYaw = static_cast<double>(s_yawClampMin);

    const float maxAngle = s_maxHeadTurnSpeed * elapsedTime;
    const float deltaYaw = static_cast<float>(targetYaw - static_cast<double>(m_totalYawCorrection));
    double clamped = -static_cast<double>(maxAngle);
    if (clamped <= static_cast<double>(deltaYaw))
    {
        if (maxAngle < deltaYaw)
            return static_cast<double>(maxAngle) + static_cast<double>(m_totalYawCorrection);
        clamped = static_cast<double>(deltaYaw);
    }
    return clamped + static_cast<double>(m_totalYawCorrection);
}
