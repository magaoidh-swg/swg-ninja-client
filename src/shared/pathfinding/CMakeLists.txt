# sharedPathfinding: PathNode / PathEdge / PathGraph / SimplePathGraph (PGRF), PathSearch (A*), Pathfinding glue, the setup / config.
# Integrate from the top level with (after src/shared/collision/floor):
#     add_subdirectory(src/shared/pathfinding)
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_collision_floor OR NOT TARGET swg_shared_debug)
    message(FATAL_ERROR "src/shared/pathfinding needs swg_shared_collision_floor and swg_shared_debug: add them first")
endif()

if(NOT TARGET swg_shared_pathfinding)
    add_library(swg_shared_pathfinding STATIC
        PathEdge.cpp
        PathNode.cpp
        PathGraph.cpp
        SimplePathGraph.cpp
        PathSearch.cpp
        Pathfinding.cpp
        SetupSharedPathfinding.cpp)
    target_include_directories(swg_shared_pathfinding PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_pathfinding PUBLIC swg_shared_collision_floor swg_shared_debug swg_shared_config)
    target_compile_features(swg_shared_pathfinding PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_pathfinding PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
