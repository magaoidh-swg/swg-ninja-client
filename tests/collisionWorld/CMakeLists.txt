# Tests of the collision world (src/shared/collision/world, ClientWorld::collide).  Built from the top level project.
#   collision_world_unit_test   ShapeTests, SpatialDatabase vs brute force, CollisionFlagSet, CollisionProperty lists, ClientWorld::collide via its terrain seam
cmake_minimum_required(VERSION 3.16)
if(NOT TARGET swg_shared_collision_world OR NOT TARGET swg_client_game_world)
    message(FATAL_ERROR "tests/collisionWorld needs swg_shared_collision_world and swg_client_game_world (build from the top level project)")
endif()

enable_testing()

add_executable(collision_world_unit_test collision_world_unit_test.cpp)
target_link_libraries(collision_world_unit_test PRIVATE swg_shared_collision_world swg_client_game_world)
target_include_directories(collision_world_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../foundation)
if(MSVC)
    target_compile_options(collision_world_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME collision_world_unit_test COMMAND collision_world_unit_test)
set_tests_properties(collision_world_unit_test PROPERTIES TIMEOUT 120)
