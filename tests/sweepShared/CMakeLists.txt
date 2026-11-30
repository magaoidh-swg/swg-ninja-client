# Tests of sharedThread and of the residual shared classes (class pools, static strings, BoundConfigFile). Standalone
#   cmake -S tests/sweepShared -B build/sweepShared -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/sweepShared && ctest --test-dir build/sweepShared
# As part of the top-level build: add_subdirectory(src/shared/thread), add_subdirectory(src/shared/residual) and add_subdirectory(tests/sweepShared).
#
#   sweep_shared_unit_test  behaviour of Thread / runThread, the class pools, the static strings and BoundConfigFile
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_sweep_shared_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_SWEEP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_SWEEP_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_SWEEP_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_SWEEP_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_thread)
    add_subdirectory(${SWG_SWEEP_ROOT}/src/shared/thread ${CMAKE_BINARY_DIR}/src_shared_thread)
endif()
if(NOT TARGET swg_shared_residual)
    add_subdirectory(${SWG_SWEEP_ROOT}/src/shared/residual ${CMAKE_BINARY_DIR}/src_shared_residual)
endif()

add_executable(sweep_shared_unit_test sweep_shared_unit_test.cpp)
target_link_libraries(sweep_shared_unit_test PRIVATE swg_shared_thread swg_shared_residual swg_shared_config)
target_include_directories(sweep_shared_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_SWEEP_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(sweep_shared_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

enable_testing()
add_test(NAME sweep_shared_unit_test COMMAND sweep_shared_unit_test)
set_tests_properties(sweep_shared_unit_test PROPERTIES TIMEOUT 120)
