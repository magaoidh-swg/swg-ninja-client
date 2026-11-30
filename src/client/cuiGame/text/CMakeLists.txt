# swg_client_cui_text -- clientUserInterface text services: CuiStringVariablesManager and CuiStringGrammarManager
# and CuiGameColorManager (table, getters, name-blink manager).
#
# Top-level integration (after src/shared/localization, src/client/ui and src/client/game/community [for CuiStringVariablesData.h]):
#     add_subdirectory(src/client/cuiGame/text)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_client_cui_text CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_CUT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_CUT_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_CUT_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_archive)
    add_subdirectory(${SWG_CUT_ROOT}/src/shared/network ${CMAKE_BINARY_DIR}/src_shared_network)
endif()
if(NOT TARGET swg_shared_unicode)
    add_subdirectory(${SWG_CUT_ROOT}/src/shared/unicode ${CMAKE_BINARY_DIR}/src_shared_unicode)
endif()
if(NOT TARGET swg_shared_localization)
    add_subdirectory(${SWG_CUT_ROOT}/src/shared/localization ${CMAKE_BINARY_DIR}/src_shared_localization)
endif()
if(NOT TARGET swg_client_ui)
    add_subdirectory(${SWG_CUT_ROOT}/src/client/ui ${CMAKE_BINARY_DIR}/src_client_ui)
endif()

add_library(swg_client_cui_text STATIC
    CuiStringVariablesManager.cpp
    CuiStringGrammarManager.cpp
    CuiGameColorManager.cpp)
# CuiStringVariablesData.h (the data record the managers fill) lives with the community managers that fill it
target_include_directories(swg_client_cui_text PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CUT_ROOT}/src/client/game/community)
target_link_libraries(swg_client_cui_text PUBLIC swg_shared_localization swg_shared_unicode swg_shared_foundation_core swg_client_ui)
target_compile_features(swg_client_cui_text PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_cui_text PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
