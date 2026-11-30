# sharedCommandParser tests.  Standalone:
#   cmake -S tests/commandParser -B build/commandParser -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/commandParser && ctest --test-dir build/commandParser
# As part of the top-level build: add_subdirectory(src/shared/commandParser), add_subdirectory(tests/commandParser).
#
# commandparser_unit_test : behaviour of CommandParser / CommandParserHistory (the texts of the message table, the help layouts, the return codes).
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_commandparser_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_CPT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_CPT_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_CPT_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)   # src/shared (terrain) links it
    add_subdirectory(${SWG_CPT_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_command_parser)
    add_subdirectory(${SWG_CPT_ROOT}/src/shared/commandParser ${CMAKE_BINARY_DIR}/src_shared_commandParser)
endif()

# TestHarness.h (the CHECK macros) lives in tests/localization/lowimage
set(SWG_LOWIMAGE_SRC "${SWG_CPT_ROOT}/tests/localization/lowimage")

enable_testing()

add_executable(commandparser_unit_test commandparser_unit_test.cpp)
target_link_libraries(commandparser_unit_test PRIVATE swg_shared_command_parser)
target_include_directories(commandparser_unit_test PRIVATE ${SWG_LOWIMAGE_SRC})
target_compile_options(commandparser_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
add_test(NAME commandparser_unit_test COMMAND commandparser_unit_test)
set_tests_properties(commandparser_unit_test PROPERTIES TIMEOUT 120)
