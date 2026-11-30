# sharedUtility services tests.  Standalone:
#   cmake -S tests/utilityServices -B build/utilityServices -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/utilityServices && ctest --test-dir build/utilityServices --output-on-failure
# As part of the top-level build: add_subdirectory(src/shared/utility/services) and add_subdirectory(tests/utilityServices).
#
#   services_unit_test   behaviour tests with hand-derived expectations (FileName, Callback, OptionManager, CachedFileManager,
#                        WorldSnapshotReaderWriter, InteriorLayoutReaderWriter, SetupSharedUtilityServices)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_utility_services_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_USV_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_USV_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_utility_services)
    add_subdirectory(${SWG_USV_ROOT}/src/shared/utility/services ${CMAKE_BINARY_DIR}/src_shared_utility_services)
endif()

enable_testing()

add_executable(services_unit_test services_unit_test.cpp)
target_link_libraries(services_unit_test PRIVATE swg_shared_utility_services)
target_include_directories(services_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_USV_ROOT}/tests/datatable)
target_compile_features(services_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(services_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME services_unit_test COMMAND services_unit_test)
set_tests_properties(services_unit_test PROPERTIES TIMEOUT 120)
