# Input tests (sharedInputMap + sharedIoWin).
# Standalone:  cmake -S tests/input -B build/input -G Ninja -DCMAKE_BUILD_TYPE=Release
#   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1), then  cmake --build build/input && ctest --test-dir build/input
# As part of the top-level build: add_subdirectory(src/shared/ioWin), add_subdirectory(src/shared/inputMap)
#   and add_subdirectory(tests/input).
#
# iowin_test           IoWin / IoWinManager behaviour
# inputmap_unit_test   InputMap behaviour on synthetic IFF data (shift states, repeats, rebinding, custom commands, write round trip)
#
# TestSupport.h is shared with other test directories.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_input_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_IN_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_IN_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_IN_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)   # src/shared/terrain (pulled in by src/shared) links it; keeps the standalone "all" target buildable
    add_subdirectory(${SWG_IN_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_ioWin)
    add_subdirectory(${SWG_IN_ROOT}/src/shared/ioWin ${CMAKE_BINARY_DIR}/src_shared_ioWin)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_IN_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()
if(NOT TARGET swg_shared_inputMap)
    add_subdirectory(${SWG_IN_ROOT}/src/shared/inputMap ${CMAKE_BINARY_DIR}/src_shared_inputMap)
endif()

function(swg_input_test name)
    add_executable(${name} ${ARGN})
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT 300)
endfunction()

swg_input_test(iowin_test iowin_test.cpp)
target_link_libraries(iowin_test PRIVATE swg_shared_ioWin)

swg_input_test(inputmap_unit_test inputmap_unit_test.cpp)
target_link_libraries(inputmap_unit_test PRIVATE swg_shared_inputMap swg_shared_file swg_shared_config)

enable_testing()
