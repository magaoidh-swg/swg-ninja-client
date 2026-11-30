# clientSkeletalAnimation animation TYPES: AnimationEnvironment, the selector / blend animation templates
# (Yaw, ActionGenerator, TimeScale, StringSelector, Speed, PriorityBlend, Direction, Proxy) with their playing animations, the controlled / timed /
# masked blend animations and AnimationPriorityMap.
#
# Added by src/client/skeletalAnimation/CMakeLists.txt (add_subdirectory(animation)).  The base library (swg_client_skeletal_animation) and this one
# depend on each other (the keyframe animations bind the "apr_scale" float of the AnimationEnvironment, SetupClientSkeletalAnimation registers the
# animation types): CMake resolves the cycle between the two static libraries.
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_skeletal_animation)
    message(FATAL_ERROR "src/client/skeletalAnimation/animation must be added from src/client/skeletalAnimation")
endif()

if(NOT TARGET swg_client_skeletal_animation_variants)
    add_library(swg_client_skeletal_animation_variants STATIC
        AnimationEnvironment.cpp
        SkeletalAnimationConfig.cpp
        TimedBlendSkeletalAnimation.cpp
        ControlledBlendSkeletalAnimation.cpp
        YawSkeletalAnimationTemplate.cpp
        YawSkeletalAnimation.cpp
        ActionGeneratorSkeletalAnimationTemplate.cpp
        ActionGeneratorSkeletalAnimation.cpp
        TimeScaleSkeletalAnimationTemplate.cpp
        TimeScaleSkeletalAnimation.cpp
        StringSelectorSkeletalAnimationTemplate.cpp
        StringSelectorSkeletalAnimation.cpp
        SpeedSkeletalAnimationTemplate.cpp
        SpeedSkeletalAnimation.cpp
        SinglePrioritySkeletalAnimation.cpp
        BasePriorityBlendAnimation.cpp
        PriorityBlendAnimation.cpp
        PriorityBlendAnimationTemplate.cpp
        DirectionSkeletalAnimationTemplate.cpp
        DirectionSkeletalAnimation.cpp
        TransformMask.cpp
        MaskedPrioritySkeletalAnimation.cpp
        ProxySkeletalAnimationTemplate.cpp
        AnimationPriorityMap.cpp)
    target_include_directories(swg_client_skeletal_animation_variants PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_skeletal_animation_variants PUBLIC swg_client_skeletal_animation swg_shared_math swg_shared_file swg_shared_foundation swg_shared_config swg_shared_debug swg_shared_random)
    target_compile_features(swg_client_skeletal_animation_variants PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_skeletal_animation_variants PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    target_link_libraries(swg_client_skeletal_animation PUBLIC swg_client_skeletal_animation_variants)
endif()
