# swg_shared_log -- sharedLog (LogManager, LogObserver, FileLogObserver, NetLogObserver/NetLogConnection, ConfigSharedLog, SetupSharedLog), the LogMessage it
# carries and the AbstractFile/StdioFile used by FileLogObserver (now the single class of src/shared/sharedFile/abstractFile).
# Integrate from the top level with:   add_subdirectory(src/shared/log)   (after src/shared/diagnostics, src/shared/unicode and src/shared/network)
cmake_minimum_required(VERSION 3.16)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_log CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_LOG_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_LOG_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_LOG_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_network_messages)
    add_subdirectory(${SWG_LOG_ROOT}/src/shared/network ${CMAKE_BINARY_DIR}/src_shared_network)
endif()
if(NOT TARGET swg_shared_unicode)
    add_subdirectory(${SWG_LOG_ROOT}/src/shared/unicode ${CMAKE_BINARY_DIR}/src_shared_unicode)
endif()
if(NOT TARGET swg_shared_diagnostics)
    add_subdirectory(${SWG_LOG_ROOT}/src/shared/diagnostics ${CMAKE_BINARY_DIR}/src_shared_diagnostics)
endif()

if(NOT TARGET swg_shared_abstract_file)
    add_subdirectory(${SWG_LOG_ROOT}/src/shared/sharedFile/abstractFile ${CMAKE_BINARY_DIR}/src_shared_abstractfile)
endif()

if(NOT TARGET swg_shared_log)
    add_library(swg_shared_log STATIC
        LogMessage.cpp
        LogObserver.cpp
        LogManager.cpp
        ConfigSharedLog.cpp
        FileLogObserver.cpp
        NetLogObserver.cpp
        SetupSharedLog.cpp)
    target_include_directories(swg_shared_log PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_log PUBLIC swg_shared_diagnostics swg_shared_network_messages swg_shared_unicode_archive swg_shared_unicode
        swg_shared_foundation_core swg_shared_config swg_shared_abstract_file)
    target_compile_features(swg_shared_log PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_log PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
