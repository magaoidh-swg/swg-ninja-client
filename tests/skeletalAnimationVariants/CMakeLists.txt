# Tests of the skeletal animation variants (src/client/skeletalAnimation/animation). Standalone:
#   cmake -S tests/skeletalAnimationVariants -B build/variants -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/variants && ctest --test-dir build/variants --output-on-failure
# As part of the top-level build: add_subdirectory(src/client/skeletalAnimation) and add_subdirectory(tests/skeletalAnimationVariants).
#
# Tests
#   variants_unit_test    synthetic IFF files through the real loaders and the runtime logic of every template / animation type: layouts, load errors, selection,
#                         blending, priorities, reference counting; hand computed expected values
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_skeletal_animation_variants_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_VAR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_VAR_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_VAR_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_VAR_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_VAR_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_client_skeletal_animation)
    add_subdirectory(${SWG_VAR_ROOT}/src/client/skeletalAnimation ${CMAKE_BINARY_DIR}/src_client_skeletalAnimation)
endif()

enable_testing()

add_executable(variants_unit_test variants_unit_test.cpp)
target_link_libraries(variants_unit_test PRIVATE swg_client_skeletal_animation_variants swg_client_skeletal_animation)
target_include_directories(variants_unit_test PRIVATE ${SWG_VAR_ROOT}/tests/skeletalAnimation)
if(MSVC)
    target_compile_options(variants_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME variants_unit_test COMMAND variants_unit_test)
