# swg_client_cui_icons -- clientUserInterface drag and drop payload and the icon manager:
#   CuiDragInfo, CuiIconManager, CuiIconManagerCallback, CuiIconManagerObjectProperties.
# Top-level integration (after src/client, src/client/cuiGame/managers, src/client/game/datapad, src/client/game/command):
#     add_subdirectory(src/client/cuiGame/icons)
# The neighbours (Game, the preferences, the socials / combat managers, the description formatters, the 3D list viewer) are reached through CuiIconHost / CuiIconViewer.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_cui_managers swg_client_ui swg_client_game_object swg_client_game_object_social swg_client_game_datapad swg_client_game_command swg_shared_game_data swg_shared_object
            swg_shared_unicode swg_shared_utility_services swg_shared_game_packaging swg_shared_foundation_core swg_shared_message_dispatch)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/cuiGame/icons needs ${dep}: add the src/shared subdirectories, src/client and src/client/cuiGame/managers first")
    endif()
endforeach()

add_library(swg_client_cui_icons STATIC
    CuiDragInfo.cpp
    CuiDragManager.cpp
    CuiIconHost.cpp
    CuiIconManager.cpp
    CuiIconManagerCallback.cpp
    CuiIconManagerObjectProperties.cpp)
target_include_directories(swg_client_cui_icons PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_cui_icons PUBLIC
    swg_client_cui_managers swg_client_ui swg_client_game_object swg_client_game_object_social swg_client_game_datapad swg_client_game_command swg_shared_game_data swg_shared_object
    swg_shared_unicode swg_shared_utility_services swg_shared_game_packaging swg_shared_foundation_core swg_shared_message_dispatch)
target_compile_features(swg_client_cui_icons PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_cui_icons PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
