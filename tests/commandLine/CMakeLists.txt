# CommandLine tests.  Standalone:
#   cmake -S tests/commandLine -B build/commandLine -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/commandLine && ctest --test-dir build/commandLine
# As part of the top-level build: add_subdirectory(src/shared/commandLine), add_subdirectory(tests/commandLine).
#
# commandline_unit_test : parser behaviour on hand-derived cases (option grammar, lexer rules, match codes).
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_commandline_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_CLT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_CLT_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_CLT_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)   # src/shared (terrain) links it
    add_subdirectory(${SWG_CLT_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_command_line)
    add_subdirectory(${SWG_CLT_ROOT}/src/shared/commandLine ${CMAKE_BINARY_DIR}/src_shared_commandLine)
endif()

enable_testing()

add_executable(commandline_unit_test commandline_unit_test.cpp)
target_link_libraries(commandline_unit_test PRIVATE swg_shared_command_line)
target_include_directories(commandline_unit_test PRIVATE ${SWG_CLT_ROOT}/tests/foundation)
target_compile_features(commandline_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(commandline_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME commandline_unit_test COMMAND commandline_unit_test)
set_tests_properties(commandline_unit_test PROPERTIES TIMEOUT 120)
