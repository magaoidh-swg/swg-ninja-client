# sharedUnicode / localization tests.  Standalone:
#   cmake -S tests/localization -B build/localization -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/localization && ctest --test-dir build/localization
# As part of the top-level build: add_subdirectory(src/shared/unicode), add_subdirectory(src/shared/localization), add_subdirectory(tests/localization).
#
# unicode_unit_test       : behaviour tests of the unicode library.
# localization_unit_test  : StringId / LocalizedString / LocalizedStringTable / LocalizationManager behaviour tests (synthetic .stf).
#
# lowimage/TestHarness.h holds the assertion helpers of these tests; other test directories include it too.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_localization_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_LOC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_LOC_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_archive)
    add_subdirectory(${SWG_LOC_ROOT}/src/shared/network ${CMAKE_BINARY_DIR}/src_shared_network)
endif()
if(NOT TARGET swg_shared_unicode)
    add_subdirectory(${SWG_LOC_ROOT}/src/shared/unicode ${CMAKE_BINARY_DIR}/src_shared_unicode)
endif()
if(EXISTS ${SWG_LOC_ROOT}/src/shared/localization/CMakeLists.txt AND NOT TARGET swg_shared_localization)
    add_subdirectory(${SWG_LOC_ROOT}/src/shared/localization ${CMAKE_BINARY_DIR}/src_shared_localization)
endif()

add_executable(unicode_unit_test unicode_unit_test.cpp)
target_link_libraries(unicode_unit_test PRIVATE swg_shared_unicode_archive)
target_include_directories(unicode_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lowimage)
target_compile_options(unicode_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)

add_executable(localization_unit_test localization_unit_test.cpp)
target_link_libraries(localization_unit_test PRIVATE swg_shared_localization)
target_include_directories(localization_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lowimage)
target_compile_options(localization_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)

enable_testing()
add_test(NAME unicode_unit_test COMMAND unicode_unit_test)
set_tests_properties(unicode_unit_test PROPERTIES TIMEOUT 120)
add_test(NAME localization_unit_test COMMAND localization_unit_test)
set_tests_properties(localization_unit_test PROPERTIES TIMEOUT 120)
