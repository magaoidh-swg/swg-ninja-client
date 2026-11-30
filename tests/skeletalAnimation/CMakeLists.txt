# clientSkeletalAnimation data tests. Standalone:
#   cmake -S tests/skeletalAnimation -B build/skeletal -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/skeletal && ctest --test-dir build/skeletal --output-on-failure
# As part of the top-level build: add_subdirectory(src/client/skeletalAnimation) and add_subdirectory(tests/skeletalAnimation).
#
# Tests
#   skeletal_unit_test    synthetic IFF files (built in memory) through the real loaders and kernels: layouts, key search, interpolation, locomotion,
#                         message thinning, template list reference counting, the 0002 Euler path and every error path
# SyntheticAnimations.h builds the synthetic files; the tests of the other animation libraries include it too.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_skeletal_animation_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_SKEL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_SKEL_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_SKEL_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_SKEL_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_SKEL_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_client_skeletal_animation)
    add_subdirectory(${SWG_SKEL_ROOT}/src/client/skeletalAnimation ${CMAKE_BINARY_DIR}/src_client_skeletalAnimation)
endif()

enable_testing()

add_executable(skeletal_unit_test skeletal_unit_test.cpp)
target_link_libraries(skeletal_unit_test PRIVATE swg_client_skeletal_animation)
if(MSVC)
    target_compile_options(skeletal_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME skeletal_unit_test COMMAND skeletal_unit_test)
