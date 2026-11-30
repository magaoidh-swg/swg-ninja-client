# clientSkeletalAnimation DATA layer: skeleton templates (.skt), keyframe / compressed keyframe animation templates (.ans KFAT / CKAT) with their
# playing instances (evaluateTransformComponents + kernels), the animation template list and the install order.
# Pure data code: depends on sharedMath (Vector/Quaternion/Transform/CompressedQuaternion), sharedFile (Iff) and sharedFoundation core (CrcString family,
# ExitChain, Fatal).  No D3D, no Object, no controller stack.
#
# Integrate from the top level with (after add_subdirectory(src/shared/math)):
#     add_subdirectory(src/client/skeletalAnimation)
#     add_subdirectory(tests/skeletalAnimation)
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_math OR NOT TARGET swg_shared_file OR NOT TARGET swg_shared_config)
    message(FATAL_ERROR "src/client/skeletalAnimation needs swg_shared_math/file/config: add_subdirectory(src/shared) and src/shared/math first")
endif()

# SkeletalAnimationTemplate::write(IffWriter &) -- the write side of Iff lives in sharedUtility services.  The top level adds it
# long before this directory; the guard is for the standalone test builds.
if(NOT TARGET swg_shared_utility_services)
    get_filename_component(SWG_SKA_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
    add_subdirectory(${SWG_SKA_ROOT}/src/shared/utility/services ${CMAKE_BINARY_DIR}/src_shared_utility_services)
endif()

if(NOT TARGET swg_client_skeletal_animation)
    add_library(swg_client_skeletal_animation STATIC
        SkeletalAnimationCommon.cpp
        SkeletalAnimation.cpp
        SkeletalAnimationTemplate.cpp
        KeyframeSkeletalAnimationTemplate.cpp
        KeyframeSkeletalAnimation.cpp
        CompressedKeyframeAnimationTemplate.cpp
        CompressedKeyframeAnimation.cpp
        SkeletonTemplate.cpp
        SetupClientSkeletalAnimation.cpp)
    target_include_directories(swg_client_skeletal_animation PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_skeletal_animation PUBLIC swg_shared_math swg_shared_file swg_shared_foundation swg_shared_config swg_shared_debug swg_shared_utility_services)
    target_compile_features(swg_client_skeletal_animation PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_skeletal_animation PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

add_subdirectory(animation)    # the animation variants (swg_client_skeletal_animation_variants, mutually dependent static libraries)
