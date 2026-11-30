# swg_shared_inputMap -- sharedInputMap (InputMap, Command, Shifts, SparseMap)
# Top-level integration: add_subdirectory(src/shared/ioWin) then add_subdirectory(src/shared/inputMap) (after src/shared/utility/services).
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_inputMap CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_IMAP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_IMAP_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_IMAP_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_ioWin)
    add_subdirectory(${SWG_IMAP_ROOT}/src/shared/ioWin ${CMAKE_BINARY_DIR}/src_shared_ioWin)
endif()
if(NOT TARGET swg_shared_utility_services)   # IffWriter (the write side of Iff, shared with sharedUtility services)
    add_subdirectory(${SWG_IMAP_ROOT}/src/shared/utility/services ${CMAKE_BINARY_DIR}/src_shared_utility_services)
endif()

add_library(swg_shared_inputMap STATIC
    InputMap.cpp
    InputMap_Command.cpp
    InputMap_Shifts.cpp
    InputMap_SparseMap.cpp)
target_include_directories(swg_shared_inputMap PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_inputMap PUBLIC swg_shared_ioWin swg_shared_utility_services swg_shared_foundation_core swg_shared_file swg_shared_config)
target_compile_features(swg_shared_inputMap PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_inputMap PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
