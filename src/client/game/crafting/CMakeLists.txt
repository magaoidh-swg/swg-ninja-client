# swg_client_game_crafting -- clientGame resource / crafting pieces: ClientUniverse, ResourceIconManager, DraftSchematicManager, DraftSchematicInfo.
# Top-level integration (after src/shared/game/resource and src/client):  add_subdirectory(src/client/game/crafting)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_client_game_crafting CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_CC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
# the client libraries are integrated through the top-level CMakeLists (src/client builds swg_client_game_object / swg_client_game_object_template)
foreach(dep swg_shared_game_resource swg_shared_game_object_template swg_shared_object_template swg_shared_localization swg_shared_utility
            swg_shared_foundation_core swg_shared_foundation swg_client_game_object swg_client_game_object_template)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/crafting needs ${dep}: add the src/shared subdirectories, src/shared/game/resource and src/client first")
    endif()
endforeach()

add_library(swg_client_game_crafting STATIC
    ClientUniverse.cpp
    DraftSchematicInfo.cpp
    DraftSchematicManager.cpp
    ResourceIconManager.cpp)
target_include_directories(swg_client_game_crafting PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_crafting PUBLIC swg_shared_game_resource swg_client_game_object swg_shared_game_object_template swg_shared_object_template
                      swg_shared_localization swg_shared_utility swg_shared_foundation_core swg_shared_foundation)
target_compile_features(swg_client_game_crafting PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_crafting PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
