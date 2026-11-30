# clientGraphics shader system tests.  Standalone:
#   cmake -S tests/clientShader -B build/clientShader -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/clientShader && ctest --test-dir build/clientShader --output-on-failure
# As part of the top-level build: add_subdirectory(src/client/graphics/shader) and add_subdirectory(tests/clientShader).
#
#   shader_unit_test        behaviour tests on hand-built IFF images (all IMPL / PASS / STAG / PFFP / EFCT / SSHT versions, capability selection,
#                           copy-on-write StaticShader overrides, switch shaders, list reference counting, Gl_api binding with a recording table)
#
# ShaderIffBuilders.h and ShaderTestSupport.h are helper headers that other test directories include.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_client_shader_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_SHD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_SHD_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_SHD_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_SHD_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_SHD_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_shared_localization)   # the graphics core needs StringId
    add_subdirectory(${SWG_SHD_ROOT}/src/shared/localization ${CMAKE_BINARY_DIR}/src_shared_localization)
endif()
if(NOT TARGET swg_client_graphics_core)  # GraphicsOptionTags, Graphics, TextureList
    add_subdirectory(${SWG_SHD_ROOT}/src/client/graphics/core ${CMAKE_BINARY_DIR}/src_client_graphics_core)
endif()
if(NOT TARGET swg_client_shader)
    add_subdirectory(${SWG_SHD_ROOT}/src/client/graphics/shader ${CMAKE_BINARY_DIR}/src_client_shader)
endif()

enable_testing()

function(swg_shd_test_target name)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_SHD_ROOT}/src/client/graphics/ClientGraphics)
    target_compile_definitions(${name} PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /utf-8)
    endif()
endfunction()

add_executable(shader_unit_test shader_unit_test.cpp)
target_link_libraries(shader_unit_test PRIVATE swg_client_shader)
swg_shd_test_target(shader_unit_test)
add_test(NAME shader_unit_test COMMAND shader_unit_test)
