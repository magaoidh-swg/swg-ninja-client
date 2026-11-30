# swg_client_toolbar -- the HUD toolbar and buff package:
#   CuiModifierManager, SwgCuiAttributeModifiers, SwgCuiButtonBar, SwgCuiToolbar,
#   SwgCuiHudActionGround, SwgCuiHudWindowManager, SwgCuiHudWindowManagerGround,
#   and (widgets/) a grid UIVolumePage, which the toolbar and the buff window need and no other package provides (see widgets/UIVolumePage.h).
# Top-level integration (after src/client and src/client/cuiGame/icons):
#     add_subdirectory(src/client/swgUserInterface/toolbar)
# The neighbours (Game, the player, CuiPreferences, the effector system, the system message window) are reached through SwgCuiToolbarHost.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_hud swg_shared_network_messages_world swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_client_cui_icons swg_shared_message_dispatch swg_shared_utility
            swg_shared_utility_services swg_shared_foundation_core swg_shared_unicode swg_shared_localization swg_client_hud swg_shared_network_messages swg_shared_network_messages_world swg_shared_game_data)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/toolbar needs ${dep}: add src/shared, src/client and src/client/cuiGame/icons first")
    endif()
endforeach()

add_library(swg_client_toolbar STATIC
    CuiModifierManager.cpp
    SwgCuiToolbarHost.cpp
    ToolbarWidgets.cpp
    SwgCuiButtonBar.cpp
    SwgCuiAttributeModifiers.cpp
    SwgCuiToolbar.cpp
    SwgCuiHudAction.cpp
    SwgCuiHudActionGround.cpp
    SwgCuiHudWindowManager.cpp
    SwgCuiHudWindowManagerGround.cpp
    widgets/UIVolumePage.cpp)
target_include_directories(swg_client_toolbar PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/widgets)
target_link_libraries(swg_client_toolbar PUBLIC
    swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_client_cui_icons swg_shared_message_dispatch swg_shared_utility
    swg_shared_utility_services swg_shared_foundation_core swg_shared_unicode swg_shared_localization swg_client_hud swg_shared_network_messages swg_shared_network_messages_world swg_shared_game_data
    swg_shared_debug)   # Log::write of reportUnimplemented
target_compile_features(swg_client_toolbar PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_toolbar PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
