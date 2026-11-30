# Tests of the floor / pathfinding code (src/shared/collision/floor, src/shared/pathfinding).  Standalone:
#   cmake -S tests/collisionFloor -B build/collisionFloor -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build build/collisionFloor && ctest --test-dir build/collisionFloor --output-on-failure
#
# Tests
#   floor_unit_test        hand made meshes: loading, walk / drop / entrance / clear queries, MultiList, path graph and A* search
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_collision_floor_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_FLR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_pathfinding)
    message(FATAL_ERROR "tests/collisionFloor needs swg_shared_pathfinding (build from the top level project)")
endif()

enable_testing()

add_executable(floor_unit_test floor_unit_test.cpp)
target_link_libraries(floor_unit_test PRIVATE swg_shared_pathfinding)
target_compile_options(floor_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
add_test(NAME floor_unit_test COMMAND floor_unit_test)
