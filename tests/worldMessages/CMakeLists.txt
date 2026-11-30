# World / space / misc message tests.
# Standalone:  cmake -S tests/worldMessages -B build/worldMessages -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing
#   scripts\setup\Enter-DevEnv.ps1), then  cmake --build build/worldMessages && ctest --test-dir build/worldMessages
# As part of the top-level build: src/shared/network (which adds messages/world) and tests/worldMessages.
#
#   world_messages_unit_test  Core3 opcode constants, hand-assembled wire bytes, random round trips, packed ship values, ObjController payloads
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_world_messages_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_WM_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_WM_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_WM_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_WM_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_WM_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_shared_network_messages_world)
    add_subdirectory(${SWG_WM_ROOT}/src/shared/network ${CMAKE_BINARY_DIR}/src_shared_network)
endif()

enable_testing()

add_executable(world_messages_unit_test world_messages_unit_test.cpp)
target_link_libraries(world_messages_unit_test PRIVATE swg_shared_network_messages_world)
if(MSVC)
    target_compile_options(world_messages_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME world_messages_unit_test COMMAND world_messages_unit_test)
set_tests_properties(world_messages_unit_test PROPERTIES TIMEOUT 120)
