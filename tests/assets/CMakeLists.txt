# Standalone build:  cmake -S tests/assets -B build/assets -G Ninja -DCMAKE_BUILD_TYPE=Release
#
#   vfs_test   the startup semantics of ConfigFile + TreeFile on a synthetic client directory that the test builds in a temporary directory
#
# InstallVfs.h and Sha256.h are helper headers that other test directories include.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_assets_tests CXX)   # standalone only; a subdirectory of the top-level project otherwise
endif()

if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()

add_executable(vfs_test vfs_test.cpp)
target_link_libraries(vfs_test PRIVATE swg_shared_file swg_shared_config swg_shared_foundation)
target_compile_features(vfs_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(vfs_test PRIVATE /W3 /D_CRT_SECURE_NO_WARNINGS)
endif()
if(MSVC)
    target_compile_options(swg_shared_foundation PRIVATE /D_CRT_SECURE_NO_WARNINGS)
    target_compile_options(swg_shared_file PRIVATE /D_CRT_SECURE_NO_WARNINGS)
    target_compile_options(swg_shared_config PRIVATE /D_CRT_SECURE_NO_WARNINGS)
endif()

enable_testing()
add_test(NAME vfs_test COMMAND vfs_test)
