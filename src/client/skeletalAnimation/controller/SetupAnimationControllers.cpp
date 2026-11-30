// SetupAnimationControllers.cpp -- see SetupAnimationControllers.h.
#include "SetupAnimationControllers.h"
#include "AlignmentTransformModifier.h"
#include "AnimationEnvironment.h"
#include "AnimationHeldItemMapper.h"
#include "AnimationMessageActionTemplate.h"
#include "AnimationNotification.h"
#include "AnimationPostureMapper.h"
#include "CallbackAnimationNotification.h"
#include "ConfigClientSkeletalAnimation.h"
#include "EditableMovementAnimationAction.h"
#include "LogicalAnimationTableTemplate.h"
#include "LookAtTransformModifier.h"
#include "ShowAttachedObjectActionTemplate.h"
#include "SkeletalAnimationDebugging.h"
#include "StateHierarchyAnimationController.h"
#include "TargetPitchTransformModifier.h"
#include "TrackAnimationController.h"

namespace
{
    bool s_installed = false;
    bool s_installedPlaybackActions = false;
    EditableMovementAnimationAction::IsMovingFunction s_previousIsMovingFunction = nullptr;
    LogicalAnimationTableTemplate::CreateAnimationControllerFunction s_previousCreateFunction = nullptr;

    // the factory behind LogicalAnimationTableTemplate::createAnimationController
    TransformAnimationController *createStateHierarchyAnimationController(const LogicalAnimationTableTemplate &latTemplate, AnimationEnvironment &animationEnvironment,
                                                                          const TransformNameMap &transformNameMap, int channel, const AnimationStatePath &initialPath)
    {
        return new StateHierarchyAnimationController(animationEnvironment, transformNameMap, latTemplate.getHierarchyTemplate(), &latTemplate, channel, initialPath);
    }
}

bool SetupAnimationControllers::isMoving(const AnimationEnvironment &animationEnvironment)
{
    const Vector &velocity = const_cast<AnimationEnvironment &>(animationEnvironment).getConstVector(AnimationEnvironmentNames::locomotionVelocity());     // "loco_vel"
    if (velocity.x == 0.0f && velocity.y == 0.0f && velocity.z == 0.0f)
        return false;
    return true;
}

void SetupAnimationControllers::install(const Data &data)
{
    if (data.installConfiguration)
        ConfigClientSkeletalAnimation::install(data.config, data.memoryClass);
    SkeletalAnimationDebugging::install();
    TrackAnimationController::install();
    StateHierarchyAnimationController::install();
    AnimationNotification::install();
    CallbackAnimationNotification::install();
    if (data.installPlaybackActions)
    {
        AnimationMessageActionTemplate::install();
        ShowAttachedObjectActionTemplate::install();
        s_installedPlaybackActions = true;
    }
    s_previousIsMovingFunction = EditableMovementAnimationAction::setIsMovingFunction(&SetupAnimationControllers::isMoving);
    s_previousCreateFunction = LogicalAnimationTableTemplate::setCreateAnimationControllerFunction(&createStateHierarchyAnimationController);
    AnimationHeldItemMapper::install(data.heldItemMapFileName);
    AnimationPostureMapper::install(data.postureMapFileName);
    LookAtTransformModifier::install();
    TargetPitchTransformModifier::install();
    s_installed = true;
}

void SetupAnimationControllers::remove()
{
    if (!s_installed)
        return;
    TargetPitchTransformModifier::remove();
    LookAtTransformModifier::remove();
    AnimationPostureMapper::remove();
    AnimationHeldItemMapper::remove();
    LogicalAnimationTableTemplate::setCreateAnimationControllerFunction(s_previousCreateFunction);
    EditableMovementAnimationAction::setIsMovingFunction(s_previousIsMovingFunction);
    if (s_installedPlaybackActions)
    {
        ShowAttachedObjectActionTemplate::remove();
        AnimationMessageActionTemplate::remove();
        s_installedPlaybackActions = false;
    }
    CallbackAnimationNotification::remove();
    AnimationNotification::remove();
    StateHierarchyAnimationController::remove();
    TrackAnimationController::remove();
    SkeletalAnimationDebugging::remove();
    ConfigClientSkeletalAnimation::remove();
    s_installed = false;
}

bool SetupAnimationControllers::isInstalled() { return s_installed; }
