# swg_client_bug_reporting -- SetupClientBugReporting, ClientBugReporting, ToolBugReporting, CrashReporterLauncher, BugReportMailer (the Blat seam).
# Blat 1.9.4 is NOT reconstructed: mail is handed to a BugReportMailer whose default logs UNIMPLEMENTED.
# Integrate from the top level with:   add_subdirectory(src/client/bugReporting)   (after src/shared/diagnostics and src/shared/foundation)
cmake_minimum_required(VERSION 3.16)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_client_bug_reporting CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_BR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_BR_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_BR_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_diagnostics)
    add_subdirectory(${SWG_BR_ROOT}/src/shared/diagnostics ${CMAKE_BINARY_DIR}/src_shared_diagnostics)
endif()

if(NOT TARGET swg_client_bug_reporting)
    add_library(swg_client_bug_reporting STATIC
        BugReportMailer.cpp
        ClientBugReporting.cpp
        ToolBugReporting.cpp
        CrashReporterLauncher.cpp
        SetupClientBugReporting.cpp)
    target_include_directories(swg_client_bug_reporting PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_bug_reporting PUBLIC swg_shared_diagnostics swg_shared_foundation_core swg_shared_config)
    target_compile_features(swg_client_bug_reporting PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_bug_reporting PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
