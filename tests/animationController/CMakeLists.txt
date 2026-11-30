# Tests of the animation controllers (src/client/skeletalAnimation/controller). Standalone:
#   cmake -S tests/animationController -B build/controller -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/controller && ctest --test-dir build/controller --output-on-failure
# As part of the top-level build: add_subdirectory(src/client/skeletalAnimation/controller) and add_subdirectory(tests/animationController).
#
# Tests
#   controller_unit_test    the controller classes on test doubles (cycle animations) and synthetic .ash / .lat / mapper files: tracks, queue, ids, idle hooks and the
#                           track mapping, add / action combiners, same track trumping, notifications and message callbacks, the state hierarchy traversal, deferred loop,
#                           actions, the mappers, the resolver, the transform modifiers and the playback actions
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_animation_controller_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_CTL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_CTL_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_CTL_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_CTL_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_CTL_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_client_animation_controller)
    message(FATAL_ERROR "tests/animationController needs swg_client_animation_controller: build from the top level (add_subdirectory(src/client/skeletalAnimation/controller) first)")
endif()

enable_testing()

add_executable(controller_unit_test controller_unit_test.cpp)
target_link_libraries(controller_unit_test PRIVATE swg_client_animation_controller)
target_include_directories(controller_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CTL_ROOT}/tests/skeletalAnimation ${SWG_CTL_ROOT}/tests/stateGraph)
if(MSVC)
    target_compile_options(controller_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME controller_unit_test COMMAND controller_unit_test)
set_tests_properties(controller_unit_test PROPERTIES TIMEOUT 300)
