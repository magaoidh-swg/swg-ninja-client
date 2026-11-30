# clientSkeletalAnimation MESH layer: .mgn / .lmg templates (MeshGeneratorTemplate family), SkeletalMeshGenerator, OcclusionZoneSet,
# MeshConstructionHelper and the software blend (CPU skinning) kernels.
#
# Integrate from the top level with (after src/client/skeletalAnimation, src/client/graphics/*):
#     add_subdirectory(src/client/skeletalAnimation/mesh)
#     add_subdirectory(tests/skeletalAnimationMesh)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_skeletal_animation swg_shared_collision swg_client_graphics_core swg_client_shader swg_shared_math swg_shared_file swg_shared_foundation swg_shared_config swg_shared_debug)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/skeletalAnimation/mesh needs ${dep}")
    endif()
endforeach()

if(NOT TARGET swg_client_skeletal_mesh)
    add_library(swg_client_skeletal_mesh STATIC
        MeshGeneratorTemplate.cpp
        OcclusionZoneSet.cpp
        CompositeMesh.cpp
        MeshConstructionHelper.cpp
        SkeletalMeshGeneratorTemplate.cpp
        SkeletalMeshGenerator.cpp
        SoftwareBlendSkinning.cpp)
    target_include_directories(swg_client_skeletal_mesh PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_skeletal_mesh PUBLIC swg_client_skeletal_animation swg_client_graphics_core swg_client_shader swg_shared_math swg_shared_collision swg_shared_file
                                                           swg_shared_foundation swg_shared_config swg_shared_debug)
    target_compile_features(swg_client_skeletal_mesh PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_skeletal_mesh PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
