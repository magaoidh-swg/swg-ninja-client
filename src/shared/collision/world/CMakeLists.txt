# sharedCollision world code: CollisionWorld, CollisionProperty, SpatialDatabase, DoorObject, CollisionNotification, CollisionDetect, ShapeTests.
# Integrate from the top level after src/shared/collision/floor:
#     add_subdirectory(src/shared/collision/world)
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_collision_floor OR NOT TARGET swg_shared_object OR NOT TARGET swg_shared_object_template)
    message(FATAL_ERROR "src/shared/collision/world needs swg_shared_collision_floor, swg_shared_object and swg_shared_object_template: add them first")
endif()

if(NOT TARGET swg_shared_collision_world)
    add_library(swg_shared_collision_world STATIC
        CollisionFlagSet.cpp
        CollisionWorldConfig.cpp
        CollisionWorldExternals.cpp
        CollisionUtilsWorld.cpp
        ShapeTests.cpp
        CollisionDetect.cpp
        CollisionProperty.cpp
        SpatialDatabase.cpp
        CollisionNotification.cpp
        BarrierObject.cpp
        DoorHelper.cpp
        DoorObject.cpp
        PortalDoors.cpp
        FootprintWorld.cpp
        CollisionResolve.cpp
        Contact3d.cpp
        Intersect3dSwept.cpp   # the swept tests (and its chain)
        CollisionSlide.cpp
        SpaceAvoidanceManager.cpp   # the sphere sweep (missile and autopilot obstacle avoidance)
        CollisionWorld.cpp)
    target_include_directories(swg_shared_collision_world PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_collision_world PUBLIC swg_shared_collision_floor swg_shared_collision swg_shared_object swg_shared_object_template
                          swg_shared_game_object_template swg_shared_random swg_shared_math swg_shared_file swg_shared_config swg_shared_foundation_core
                          swg_shared_log)   # LogManager: the slow-frame collision report of CollisionWorld::update
    target_compile_features(swg_shared_collision_world PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_collision_world PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
