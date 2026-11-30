# Animation CONTROLLER layer: TrackAnimationController (+Track, TrackTemplate, factories, AddAnimation, PriorityBlendAnimation),
# TransformAnimationController, StateHierarchyAnimationController, TransformAnimationResolver, AnimationNotification / CallbackAnimationNotification,
# AnimationHeldItemMapper / AnimationPostureMapper, the transform modifiers (LookAt, TargetPitch, ZeroTranslation, Alignment), ConfigClientSkeletalAnimation,
# SkeletalAnimationDebugging and the playback actions ShowAttachedObjectAction / AnimationMessageAction (with their templates).
#
# Integrate from the top level with (after src/client/skeletalAnimation, src/client/skeletalAnimation/stateGraph and src/client/animation):
#     add_subdirectory(src/client/skeletalAnimation/controller)
#     add_subdirectory(tests/animationController)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_skeletal_animation swg_client_animation_state_graph swg_client_animation swg_shared_object swg_shared_math swg_shared_file swg_shared_foundation
            swg_shared_foundation_core swg_shared_config swg_shared_diagnostics)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/skeletalAnimation/controller needs ${dep}")
    endif()
endforeach()

if(NOT TARGET swg_client_animation_controller)
    add_library(swg_client_animation_controller STATIC
        ConfigClientSkeletalAnimation.cpp
        AnimationControllerHooks.cpp
        SkeletalAnimationDebugging.cpp
        AnimationNotification.cpp
        CallbackAnimationNotification.cpp
        SkeletalAnimationNotification.cpp
        TransformAnimationController.cpp
        TrackAnimationController.cpp
        TrackAnimationControllerTrack.cpp
        TrackAnimationControllerBlend.cpp
        StateHierarchyAnimationController.cpp
        TransformAnimationResolver.cpp
        AnimationHeldItemMapper.cpp
        AnimationPostureMapper.cpp
        TransformModifier.cpp
        LookAtTransformModifier.cpp
        TargetPitchTransformModifier.cpp
        ZeroTranslationTransformModifier.cpp
        AlignmentTransformModifier.cpp
        ShowAttachedObjectActionTemplate.cpp
        ShowAttachedObjectAction.cpp
        AnimationMessageActionTemplate.cpp
        AnimationMessageAction.cpp
        SetupAnimationControllers.cpp)
    target_include_directories(swg_client_animation_controller PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_animation_controller PUBLIC swg_client_skeletal_animation swg_client_animation_state_graph swg_client_animation swg_shared_object
                          swg_shared_math swg_shared_file swg_shared_foundation swg_shared_foundation_core swg_shared_config swg_shared_diagnostics)
    target_compile_features(swg_client_animation_controller PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_animation_controller PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
