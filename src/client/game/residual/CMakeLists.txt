# swg_client_game_residual -- the remaining clientGame classes: Species (+ its generated
# name table), InputActivityManager, ClientHeadTracking, SunTrackingObject, GameAnimationMessageCallback, DroidProgramSizeManager, PreloadedAssetManager and the
# OverheadMap state / projection logic.
#
# Top-level integration (after src/shared/object, container, ioWin, diagnostics, utility/services, network, localization, unicode):
#     add_subdirectory(src/client/game/residual)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_client_game_residual CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_CGR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_CGR_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_CGR_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_CGR_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_CGR_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_shared_unicode)
    add_subdirectory(${SWG_CGR_ROOT}/src/shared/unicode ${CMAKE_BINARY_DIR}/src_shared_unicode)
endif()
if(NOT TARGET swg_shared_localization)
    add_subdirectory(${SWG_CGR_ROOT}/src/shared/localization ${CMAKE_BINARY_DIR}/src_shared_localization)
endif()
if(NOT TARGET swg_shared_network_messages)
    add_subdirectory(${SWG_CGR_ROOT}/src/shared/network ${CMAKE_BINARY_DIR}/src_shared_network)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_CGR_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()
if(NOT TARGET swg_shared_utility_services)
    add_subdirectory(${SWG_CGR_ROOT}/src/shared/utility/services ${CMAKE_BINARY_DIR}/src_shared_utility_services)
endif()
if(NOT TARGET swg_shared_diagnostics)
    add_subdirectory(${SWG_CGR_ROOT}/src/shared/diagnostics ${CMAKE_BINARY_DIR}/src_shared_diagnostics)
endif()
if(NOT TARGET swg_shared_ioWin)
    add_subdirectory(${SWG_CGR_ROOT}/src/shared/ioWin ${CMAKE_BINARY_DIR}/src_shared_ioWin)
endif()
if(NOT TARGET swg_shared_container)
    add_subdirectory(${SWG_CGR_ROOT}/src/shared/container ${CMAKE_BINARY_DIR}/src_shared_container)
endif()
if(NOT TARGET swg_shared_object)
    add_subdirectory(${SWG_CGR_ROOT}/src/shared/object ${CMAKE_BINARY_DIR}/src_shared_object)
endif()

if(NOT TARGET swg_client_game_residual)
    add_library(swg_client_game_residual STATIC
        Species.cpp
        InputActivityManager.cpp
        ClientHeadTracking.cpp
        ClientHeadTrackingWin32.cpp
        SunTrackingObject.cpp
        GameAnimationMessageCallback.cpp
        DroidProgramSizeManager.cpp
        PreloadedAssetManager.cpp
        OverheadMap.cpp)
    target_include_directories(swg_client_game_residual PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_game_residual PUBLIC
        swg_shared_object swg_shared_container swg_shared_ioWin swg_shared_network_messages swg_shared_utility_services swg_shared_utility
        swg_shared_localization swg_shared_unicode swg_shared_diagnostics swg_shared_math swg_shared_foundation_core)
    target_compile_features(swg_client_game_residual PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_game_residual PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

# the x87 blocks of this library as ml64 routines on x64 (cmake/SwgClientX87.cmake; nothing on x86)
if(TARGET swg_client_game_residual)
    swg_use_client_x87(swg_client_game_residual)
endif()
