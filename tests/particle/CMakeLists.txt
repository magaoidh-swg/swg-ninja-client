# clientParticle data tests.  Standalone:
#   cmake -S tests/particle -B build/particle -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/particle && ctest --test-dir build/particle --output-on-failure
# As part of the top-level build: add_subdirectory(src/client/particle/template) and add_subdirectory(tests/particle).
#
#   particle_unit_test    behaviour tests on hand-built IFF images: every loader version, the write/load round trip of every class, defaults, the
#                         emitter shapes, color ramp sampling, texture UVs, config clamping, error paths
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_particle_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_PRT_TEST_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_particle_template)
    add_subdirectory(${SWG_PRT_TEST_ROOT}/src/client/particle/template ${CMAKE_BINARY_DIR}/src_client_particle_template)
endif()

enable_testing()

add_executable(particle_unit_test particle_unit_test.cpp)
target_link_libraries(particle_unit_test PRIVATE swg_client_particle_template)
target_include_directories(particle_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_PRT_TEST_ROOT}/src/client/graphics/ClientGraphics)
target_compile_definitions(particle_unit_test PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
if(MSVC)
    target_compile_options(particle_unit_test PRIVATE /W4 /utf-8)
endif()
add_test(NAME particle_unit_test COMMAND particle_unit_test)
