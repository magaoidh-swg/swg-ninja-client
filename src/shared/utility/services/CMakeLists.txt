# swg_shared_utility_services -- sharedUtility services: OptionManager (LocalMachine/CurrentUser), FileName, CachedFileManager,
# Callback/CallbackReceiver, WorldSnapshotReaderWriter (.ws), InteriorLayoutReaderWriter (.lay), ConfigSharedUtility.
# Top-level integration: add_subdirectory(src/shared/utility/services) after add_subdirectory(src/shared/utility)
#                        and add_subdirectory(src/shared/math).
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_utility_services CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_SUS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_SUS_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_SUS_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_SUS_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_SUS_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_SUS_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()

add_library(swg_shared_utility_services STATIC
    ConfigSharedUtility.cpp
    IffWriter.cpp
    FileName.cpp
    Callback.cpp
    CachedFileManager.cpp
    OptionManager.cpp
    LocalMachineOptionManager.cpp
    WorldSnapshotReaderWriter.cpp
    InteriorLayoutReaderWriter.cpp
    SetupSharedUtilityServices.cpp)
target_include_directories(swg_shared_utility_services PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_utility_services PUBLIC swg_shared_utility swg_shared_math swg_shared_foundation_core
    swg_shared_file swg_shared_foundation swg_shared_config swg_shared_debug)
target_compile_features(swg_shared_utility_services PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_utility_services PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
