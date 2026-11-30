# swg_client_game_customization -- clientGame SlotRule (SlotOccupied / Negate / And / Or rules), SlotRuleManager (customization/slot_rule_manager.iff) and
# SlotCustomizationVariable.
# Top-level: add_subdirectory(src/client/game/customization) after src/shared/customizationData and src/shared/container.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_client_game_customization CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_CGC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_customization_data)
    add_subdirectory(${SWG_CGC_ROOT}/src/shared/customizationData ${CMAKE_BINARY_DIR}/src_shared_customizationData)
endif()
if(NOT TARGET swg_shared_container)
    add_subdirectory(${SWG_CGC_ROOT}/src/shared/container ${CMAKE_BINARY_DIR}/src_shared_container)
endif()

if(NOT TARGET swg_client_game_customization)
    add_library(swg_client_game_customization STATIC
        SlotRule.cpp
        SlotRuleManager.cpp
        SlotCustomizationVariable.cpp)
    target_include_directories(swg_client_game_customization PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_game_customization PUBLIC swg_shared_customization_data swg_shared_container swg_shared_utility swg_shared_file swg_shared_foundation_core)
    target_compile_features(swg_client_game_customization PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_game_customization PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
