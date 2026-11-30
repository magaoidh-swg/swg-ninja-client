# tests: walk with collision (CollisionResolve / Contact3d / CollisionSlide, ClientCollisionProperty).
# One ctest regex selects them all:  ^w8_23_
#   w8_23_collision_test     the slides, the contacts, resolveSweep with hand built walls, MoveSegment, ClientCollisionProperty
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_collision_world swg_client_game_object swg_client_game_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "tests/w8_23 needs ${dep}")
    endif()
endforeach()

get_filename_component(SWG_W823_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

add_executable(w8_23_collision_test w8_23_collision_test.cpp)
target_link_libraries(w8_23_collision_test PRIVATE swg_shared_collision_world swg_client_game_object)
target_include_directories(w8_23_collision_test PRIVATE ${SWG_W823_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(w8_23_collision_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w8_23_collision_test COMMAND w8_23_collision_test)
set_tests_properties(w8_23_collision_test PROPERTIES TIMEOUT 120)
