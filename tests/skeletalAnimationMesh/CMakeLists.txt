# clientSkeletalAnimation MESH layer tests (src/client/skeletalAnimation/mesh).  Part of the top-level build (add_subdirectory(tests/skeletalAnimationMesh)).
#
# Tests
#   mesh_unit_test    synthetic IFF files (built in memory) through the real loaders: .mgn versions 0002/0003/0004, blend targets, hardpoints, occlusion zones,
#                     OcclusionZoneSet, MeshConstructionHelper, the generator path, the skinning kernels against straightforward reference arithmetic
get_filename_component(SWG_MESH_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_executable(mesh_unit_test mesh_unit_test.cpp)
target_link_libraries(mesh_unit_test PRIVATE swg_client_skeletal_mesh)
target_include_directories(mesh_unit_test PRIVATE ${SWG_MESH_ROOT}/tests/skeletalAnimation)
if(MSVC)
    target_compile_options(mesh_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME mesh_unit_test COMMAND mesh_unit_test)
