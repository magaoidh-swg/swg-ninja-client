# swg_shared_diagnostics -- sharedDebug (Report, DebugFlags, DebugKey, InstallTimer, Profiler(+Timer), CallStackCollector, DataLint, DebugHelp, SetupSharedDebug)
# and the sharedRemoteDebugServer connection.
# Integrate from the top level with:   add_subdirectory(src/shared/diagnostics)   (after add_subdirectory(src/shared/foundation))
cmake_minimum_required(VERSION 3.16)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_diagnostics CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_DIAG_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_DIAG_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_DIAG_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_archive)
    add_subdirectory(${SWG_DIAG_ROOT}/src/shared/network ${CMAKE_BINARY_DIR}/src_shared_network)
endif()

if(NOT TARGET swg_shared_diagnostics)
    add_library(swg_shared_diagnostics STATIC
        Report.cpp
        DebugFlags.cpp
        DebugKey.cpp
        InstallTimer.cpp
        ProfilerTimer.cpp
        Profiler.cpp
        DebugHelp.cpp
        CallStackCollector.cpp
        DataLint.cpp
        SetupSharedDebug.cpp
        NetworkConnection.cpp
        RemoteDebug.cpp
        SharedRemoteDebugServer.cpp)
    target_include_directories(swg_shared_diagnostics PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_diagnostics PUBLIC swg_shared_foundation_core swg_shared_foundation swg_shared_config swg_shared_debug swg_shared_archive)
    target_compile_features(swg_shared_diagnostics PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_diagnostics PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
