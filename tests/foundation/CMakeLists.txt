# sharedFoundation core tests. Standalone:  cmake -S tests/foundation -B build/foundation -G Ninja -DCMAKE_BUILD_TYPE=Release
#   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1), then  cmake --build build/foundation && ctest --test-dir build/foundation
# As part of the top-level build: add_subdirectory(src/shared/foundation) and add_subdirectory(tests/foundation).
#
# foundation_core_test   : behaviour tests of the sharedFoundation services.
# automated_desktop_test : the AutomatedDesktop policy (a test run leaves the user's desktop alone).
# headless_os_test       : Os::openURL / Os::copyTextToClipboard in headless mode, with the Win32 imports replaced by fakes.
#
# TestHarness.h is the assertion header shared by most test directories.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_foundation_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_FND_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_FND_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_FND_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()

add_executable(foundation_core_test foundation_core_test.cpp)
target_link_libraries(foundation_core_test PRIVATE swg_shared_foundation_core)
target_include_directories(foundation_core_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
if(MSVC)
    target_compile_options(foundation_core_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

enable_testing()
add_executable(automated_desktop_test automated_desktop_test.cpp)
target_include_directories(automated_desktop_test PRIVATE "${SWG_FND_ROOT}/src/shared/foundation")
add_test(NAME automated_desktop_test COMMAND automated_desktop_test)
set_tests_properties(automated_desktop_test PROPERTIES TIMEOUT 120)
add_executable(headless_os_test headless_os_test.cpp)
target_link_libraries(headless_os_test PRIVATE swg_shared_foundation_core)
add_test(NAME headless_os_test COMMAND headless_os_test)
set_tests_properties(headless_os_test PROPERTIES TIMEOUT 120)
add_test(NAME foundation_core_test COMMAND foundation_core_test)
set_tests_properties(foundation_core_test PROPERTIES TIMEOUT 120)
