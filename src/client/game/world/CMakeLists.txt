# swg_client_game_world -- ClientWorld on the sharedObject World: the sphere tree backed tangible lists, the notifications that put created objects into
# the world, the camera / light lists, the world queries and the collision queries (the SphereTree template
# itself is src/shared/math/SphereTree.h).
# Needs (all added by the top-level CMakeLists): swg_shared_object, swg_shared_math, swg_shared_collision, swg_client_game_object.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_object swg_shared_math swg_shared_collision swg_client_game_object)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/world needs ${dep}: add the src/shared subdirectories and src/client/game/object first")
    endif()
endforeach()

add_library(swg_client_game_world STATIC
    ClientWorldExternals.cpp
    ClientWorldCollide.cpp
    ClientWorld.cpp)
target_include_directories(swg_client_game_world PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_world PUBLIC swg_shared_object swg_shared_math swg_shared_collision swg_client_game_object
                      swg_shared_fast_collision)   # the fastCollision measurement of ClientWorld::collide (SWG_W35_02_STATS)
target_compile_features(swg_client_game_world PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_world PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
