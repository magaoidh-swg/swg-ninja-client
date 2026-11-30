# sharedDebug / sharedRemoteDebugServer tests.  Standalone:
#   cmake -S tests/diagnostics -B build/diagnostics -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/diagnostics && ctest --test-dir build/diagnostics --output-on-failure
# As part of the top-level build: add_subdirectory(src/shared/diagnostics) and add_subdirectory(tests/diagnostics).
#
#   diagnostics_unit_test  behaviour tests with hand-derived expectations (Report, DebugFlags, InstallTimer, ProfilerTimer, Profiler text, DataLint files,
#                          CallStackCollector quirks, DebugHelp, RemoteDebug protocol, SharedRemoteDebugServer, NetworkConnection seam)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_diagnostics_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_DGT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_DGT_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_diagnostics)
    add_subdirectory(${SWG_DGT_ROOT}/src/shared/diagnostics ${CMAKE_BINARY_DIR}/src_shared_diagnostics)
endif()

enable_testing()

add_executable(diagnostics_unit_test diagnostics_unit_test.cpp)
target_link_libraries(diagnostics_unit_test PRIVATE swg_shared_diagnostics)
target_include_directories(diagnostics_unit_test PRIVATE ${SWG_DGT_ROOT}/tests/foundation)
target_compile_features(diagnostics_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(diagnostics_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME diagnostics_unit_test COMMAND diagnostics_unit_test)
set_tests_properties(diagnostics_unit_test PROPERTIES TIMEOUT 120)
