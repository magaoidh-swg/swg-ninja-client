# sharedMath / sharedRandom tests.  Standalone:
#   cmake -S tests/math -B build/math -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/math && ctest --test-dir build/math --output-on-failure
# As part of the top-level build: add_subdirectory(src/shared/random), add_subdirectory(src/shared/math),
# add_subdirectory(tests/math).
#
# Tests
#   math_unit_test       algebraic / behavioural tests of every class (no external files)
#   x87_precision_bench  X87::Rounder reads the precision control correctly and is not slower than a _controlfp_s based one
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_math_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_MATH_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_MATH_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_MATH_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_MATH_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_MATH_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()

enable_testing()

add_executable(math_unit_test math_unit_test.cpp)
target_link_libraries(math_unit_test PRIVATE swg_shared_math)
target_include_directories(math_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
if(MSVC)
    target_compile_options(math_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME math_unit_test COMMAND math_unit_test)

# x87_precision_bench: X87::Rounder (one fnstcw) against a construction that calls _controlfp_s, on a Vector::normalize shaped function
add_executable(x87_precision_bench x87_precision_bench.cpp)
target_link_libraries(x87_precision_bench PRIVATE swg_shared_math)
target_include_directories(x87_precision_bench PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
if(MSVC)
    target_compile_options(x87_precision_bench PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME x87_precision_bench COMMAND x87_precision_bench)
set_tests_properties(x87_precision_bench PROPERTIES TIMEOUT 120)
