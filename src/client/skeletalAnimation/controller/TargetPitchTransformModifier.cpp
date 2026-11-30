// TargetPitchTransformModifier.cpp -- see TargetPitchTransformModifier.h.
#include "TargetPitchTransformModifier.h"
#include "AnimationControllerHooks.h"
#include "AnimationStateNameIdManager.h"
#include "AnimationStatePath.h"
#include "ConfigClientSkeletalAnimation.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Object.h"
#include "Quaternion.h"
#include "StateHierarchyAnimationController.h"
#include "TransformAnimationController.h"
#include "TransformAnimationResolver.h"
#include <algorithm>
#include <cmath>

namespace
{
    const float kPi = 3.1415927410125732f;
    const float kPiOver180 = static_cast<float>(static_cast<double>(kPi) * static_cast<double>(0.0055555556900799274f));

    bool s_installed = false;
    bool s_disableModifier = false;
    float s_pitchClampMax = 0.0f;
    float s_pitchClampMin = 0.0f;
    AnimationStateNameId s_combatStateId;
    TargetPitchTransformModifier::GetCameraFunction s_getCameraFunction = nullptr;
}

void TargetPitchTransformModifier::install()
{
    const double clampDegrees = static_cast<double>(ConfigClientSkeletalAnimation::getTargetPitchClampDegrees());
    s_pitchClampMax = static_cast<float>(clampDegrees * static_cast<double>(kPiOver180));
    s_pitchClampMin = static_cast<float>(-(clampDegrees * static_cast<double>(kPiOver180)));
    if (s_pitchClampMax < s_pitchClampMin)
        std::swap(s_pitchClampMax, s_pitchClampMin);
    s_combatStateId = AnimationStateNameIdManager::createId(CrcLowerString("combat"));       // "combat"
    DebugFlags::registerFlag(s_disableModifier, "ClientSkeletalAnimation/TargetModifier", "disableModifier");
    s_installed = true;
    ExitChain::add(TargetPitchTransformModifier::remove, "TargetPitchTransformModifier");
}

void TargetPitchTransformModifier::remove()
{
    DebugFlags::unregisterFlag(s_disableModifier);
    s_installed = false;
}

bool TargetPitchTransformModifier::isInstalled() { return s_installed; }
void TargetPitchTransformModifier::setGetCameraFunction(GetCameraFunction function) { s_getCameraFunction = function; }
void TargetPitchTransformModifier::setDisableModifier(bool disable) { s_disableModifier = disable; }
float TargetPitchTransformModifier::getPitchClampMax() { return s_pitchClampMax; }
float TargetPitchTransformModifier::getPitchClampMin() { return s_pitchClampMin; }
AnimationStateNameId TargetPitchTransformModifier::getCombatStateId() { return s_combatStateId; }

TargetPitchTransformModifier::TargetPitchTransformModifier() : TransformModifier() {}
TargetPitchTransformModifier::~TargetPitchTransformModifier() {}

bool TargetPitchTransformModifier::modifyTransform(float, const Skeleton &skeleton, const CrcString &, const Transform &, const Transform &, Transform &transform_l2o)
{
    if (s_disableModifier)
        return false;

    SkeletalAppearance2 *const appearance = AnimationControllerHooks::getSkeletonAppearance(skeleton);
    if (!appearance)
        return false;

    // only while the destination state path of the primary controller contains the "combat" state
    TransformAnimationResolver *const resolver = AnimationControllerHooks::getAppearanceAnimationResolver(*appearance);
    TransformAnimationController *const controller = resolver ? resolver->getAnimationController(0) : nullptr;
    if (controller)
    {
        const StateHierarchyAnimationController *const shController = static_cast<const TransformAnimationController *>(controller)->asStateHierarchyAnimationController();
        if (shController && !shController->getDestinationPath().hasState(s_combatStateId))
            return false;
    }

    Object *const owner = AnimationControllerHooks::getAppearanceOwner(*appearance);
    Object *const targetObject = AnimationControllerHooks::getAppearanceTargetObject(*appearance);
    if (!owner || !targetObject || targetObject == owner)
        return false;

    // the target in the frame of the joint (the vector is formed from the object space position minus the joint position)
    const Vector targetPosition_o = owner->getTransform_o2w().rotateTranslate_p2l(targetObject->getAppearanceSphereCenter_w());
    const float (*m)[4] = transform_l2o.matrix;
    Vector direction(targetPosition_o.x - m[0][3], targetPosition_o.y - m[1][3], targetPosition_o.z - m[2][3]);
    if (!direction.normalize())
        return false;

    const double horizontal = std::sqrt(static_cast<double>(direction.x) * static_cast<double>(direction.x) + static_cast<double>(direction.z) * static_cast<double>(direction.z));
    const double pitch = -std::atan2(-static_cast<double>(direction.y), horizontal);
    float clampedPitch;
    if (static_cast<double>(s_pitchClampMin) <= pitch)
        clampedPitch = (pitch <= static_cast<double>(s_pitchClampMax)) ? static_cast<float>(pitch) : s_pitchClampMax;
    else
        clampedPitch = s_pitchClampMin;

    // the rotation axis: direction x (0, 1, 0), expressed in the frame of the joint
    const Vector up(Vector::unitY);
    const float crossZ = direction.x * up.y - direction.y * up.x;
    const float crossY = direction.z * up.x - direction.x * up.z;
    const float crossX = direction.y * up.z - direction.z * up.y;
    Vector axis;
    axis.z = static_cast<float>(static_cast<double>(crossZ) * m[2][2] + static_cast<double>(crossY) * m[1][2] + static_cast<double>(crossX) * m[0][2]);
    axis.y = static_cast<float>(static_cast<double>(crossZ) * m[2][1] + static_cast<double>(crossY) * m[1][1] + static_cast<double>(crossX) * m[0][1]);
    axis.x = static_cast<float>(static_cast<double>(crossX) * m[0][0] + static_cast<double>(crossZ) * m[2][0] + static_cast<double>(crossY) * m[1][0]);

    const Quaternion rotation(clampedPitch, axis);
    Transform rotationTransform(Transform::IF_none);
    rotation.getTransform(&rotationTransform);

    const float translationX = transform_l2o.matrix[0][3];
    const float translationY = transform_l2o.matrix[1][3];
    const float translationZ = transform_l2o.matrix[2][3];
    transform_l2o.matrix[0][3] = 0.0f;
    transform_l2o.matrix[1][3] = 0.0f;
    transform_l2o.matrix[2][3] = 0.0f;
    Transform result(Transform::IF_none);
    result.multiply(transform_l2o, rotationTransform);
    transform_l2o = result;
    transform_l2o.matrix[0][3] = translationX;
    transform_l2o.matrix[1][3] = translationY;
    transform_l2o.matrix[2][3] = translationZ;
    return true;
}
