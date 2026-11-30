# swg_client_game_resource -- clientGame ResourceTypeManager (resource type id -> display name / resource class name).
# Top-level integration (after src/shared/game/resource, src/client/game/crafting, src/client/game/datapad, src/client/game/command, src/client/cuiGame/text):
#     add_subdirectory(src/client/game/resource)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_game_resource swg_client_game_crafting swg_client_game_datapad swg_client_game_command swg_client_cui_text swg_shared_unicode
            swg_shared_localization swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/resource needs ${dep}: add the src/shared subdirectories, src/client, game/crafting, game/datapad, game/command and cuiGame/text first")
    endif()
endforeach()

add_library(swg_client_game_resource STATIC
    ResourceTypeManager.cpp)
target_include_directories(swg_client_game_resource PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_resource PUBLIC
    swg_shared_game_resource swg_client_game_crafting swg_client_game_datapad swg_client_game_command swg_client_cui_text swg_shared_unicode
    swg_shared_localization swg_shared_foundation_core)
target_compile_features(swg_client_game_resource PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_resource PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
