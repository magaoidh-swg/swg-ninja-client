# sharedCollision floor code: Floor, FloorMesh (.flr), FloorTri, FloorLocator, FloorManager, Footprint (contact side), MultiList,
# ConfigSharedCollision, the 2d / 3d geometry primitives they call
# and the helpers listed in FloorGeometry.h.
# Integrate from the top level with (after src/shared, foundation, random, math, collision, objectTemplate and object):
#     add_subdirectory(src/shared/collision/floor)
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_collision OR NOT TARGET swg_shared_object OR NOT TARGET swg_shared_object_template OR NOT TARGET swg_shared_random)
    message(FATAL_ERROR "src/shared/collision/floor needs swg_shared_collision, swg_shared_object, swg_shared_object_template and swg_shared_random: add them first")
endif()

if(NOT TARGET swg_shared_collision_floor)
    add_library(swg_shared_collision_floor STATIC
        FloorTri.cpp
        FloorGeometry.cpp
        ConfigSharedCollision.cpp
        MultiList.cpp
        FloorLocator.cpp
        FloorMesh.cpp
        FloorMeshQueries.cpp
        FloorManager.cpp
        Floor.cpp
        Footprint.cpp
        CollisionUtils.cpp
        FloorObjectHooks.cpp)   # the sharedObject floor seams bound to this library
    target_include_directories(swg_shared_collision_floor PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_collision_floor PUBLIC swg_shared_collision swg_shared_object swg_shared_object_template
                          swg_shared_random swg_shared_math swg_shared_file swg_shared_config swg_shared_foundation_core)
    target_compile_features(swg_shared_collision_floor PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_collision_floor PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
