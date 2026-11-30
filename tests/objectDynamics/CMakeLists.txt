# object-dynamics-and-movement tests.  Standalone:
#   cmake -S tests/objectDynamics -B build/objectDynamics -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/objectDynamics && ctest --test-dir build/objectDynamics --output-on-failure
# As part of the top-level build: add_subdirectory(src/shared/objectDynamics) and add_subdirectory(tests/objectDynamics).
#
#   dynamics_unit_test   behavioural tests of the Dynamics family / MovementTable (no external files)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_object_dynamics_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_ODT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_object_dynamics)
    add_subdirectory(${SWG_ODT_ROOT}/src/shared/objectDynamics ${CMAKE_BINARY_DIR}/src_shared_objectDynamics)
endif()

if(NOT TARGET swg_client_game_dynamics)
    add_subdirectory(${SWG_ODT_ROOT}/src/client/game/dynamics ${CMAKE_BINARY_DIR}/src_client_game_dynamics)
endif()

enable_testing()

add_executable(dynamics_unit_test dynamics_unit_test.cpp)
target_link_libraries(dynamics_unit_test PRIVATE swg_client_game_dynamics swg_shared_object_dynamics)
target_include_directories(dynamics_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_ODT_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(dynamics_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME dynamics_unit_test COMMAND dynamics_unit_test)
set_tests_properties(dynamics_unit_test PROPERTIES TIMEOUT 120)
