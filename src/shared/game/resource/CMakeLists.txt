# swg_shared_game_resource -- sharedGame resource class tree and crafting data: Universe, ResourceClassObject (+ the resource_tree.iff loader),
# Crafting::SimpleIngredient / IngredientSlot and the crafting name tables.
# Top-level integration (after src/shared/utility and src/shared/localization):  add_subdirectory(src/shared/game/resource)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_game_resource CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_GR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_GR_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_GR_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)   # src/shared/terrain (pulled in by src/shared) links it
    add_subdirectory(${SWG_GR_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_GR_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()
if(NOT TARGET swg_shared_localization)
    add_subdirectory(${SWG_GR_ROOT}/src/shared/localization ${CMAKE_BINARY_DIR}/src_shared_localization)
endif()

add_library(swg_shared_game_resource STATIC
    CraftingData.cpp
    ResourceClassObject.cpp
    Universe.cpp)
target_include_directories(swg_shared_game_resource PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_game_resource PUBLIC swg_shared_localization swg_shared_utility swg_shared_foundation_core swg_shared_file swg_shared_foundation)
target_compile_features(swg_shared_game_resource PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_game_resource PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
