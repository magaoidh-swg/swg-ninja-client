# sharedCollision extent tests.  Standalone:
#   cmake -S tests/collision -B build/collision -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/collision && ctest --test-dir build/collision --output-on-failure
# As part of the top-level build: add_subdirectory(src/shared/random), add_subdirectory(src/shared/math),
# add_subdirectory(src/shared/collision), add_subdirectory(tests/collision).
#
# Tests
#   collision_unit_test    behaviour of every extent class on hand-made inputs (no external files)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_collision_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_COL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_COL_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_COL_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_COL_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_COL_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_shared_collision)
    add_subdirectory(${SWG_COL_ROOT}/src/shared/collision ${CMAKE_BINARY_DIR}/src_shared_collision)
endif()

enable_testing()

add_executable(collision_unit_test collision_unit_test.cpp)
target_link_libraries(collision_unit_test PRIVATE swg_shared_collision)
if(MSVC)
    target_compile_options(collision_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME collision_unit_test COMMAND collision_unit_test)
