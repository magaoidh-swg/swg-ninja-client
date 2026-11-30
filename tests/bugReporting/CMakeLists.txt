# Bug / crash reporting tests.  Standalone
#   cmake -S tests/bugReporting -B build/bugReporting -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/bugReporting && ctest --test-dir build/bugReporting
# As part of the top-level build: add_subdirectory(src/shared/crashReport), add_subdirectory(src/client/bugReporting), add_subdirectory(tests/bugReporting).
#
# bugreporting_unit_test : ToolBugReporting / ClientBugReporting text and file behaviour, CrashReporterLauncher against CrashReporterStub.exe
#                          (real CreateEvent / CreateProcess), ExceptionHandler report, CrashReportInformation.  No mail is sent (recording mailer).
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_bugreporting_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_BRT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_BRT_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_BRT_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)   # src/shared (terrain) links it
    add_subdirectory(${SWG_BRT_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_crash_report)
    add_subdirectory(${SWG_BRT_ROOT}/src/shared/crashReport ${CMAKE_BINARY_DIR}/src_shared_crashReport)
endif()
if(NOT TARGET swg_client_bug_reporting)
    add_subdirectory(${SWG_BRT_ROOT}/src/client/bugReporting ${CMAKE_BINARY_DIR}/src_client_bugReporting)
endif()

enable_testing()

add_executable(CrashReporterStub CrashReporterStub.cpp)
target_compile_features(CrashReporterStub PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(CrashReporterStub PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

add_executable(bugreporting_unit_test bugreporting_unit_test.cpp)
target_link_libraries(bugreporting_unit_test PRIVATE swg_client_bug_reporting swg_shared_crash_report)
target_include_directories(bugreporting_unit_test PRIVATE ${SWG_BRT_ROOT}/tests/foundation)
target_compile_features(bugreporting_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(bugreporting_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_dependencies(bugreporting_unit_test CrashReporterStub)
add_test(NAME bugreporting_unit_test COMMAND bugreporting_unit_test)
set_tests_properties(bugreporting_unit_test PROPERTIES TIMEOUT 180)
