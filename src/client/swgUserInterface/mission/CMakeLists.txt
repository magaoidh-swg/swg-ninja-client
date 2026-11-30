# swg_client_cui_mission -- the mission terminal screens: SwgCuiMissionBrowser with its TableModel, SwgCuiMissionDetails and
# CuiMissionManager (the client side of the mission terminal messages, the ten per type mission lists and the text formatters), the mission messages and the
# StringIds of the "ui_mission" table.
#
# Integration (top level, after src/client/swgUserInterface/character, cuiGame/overlays, game/objectSocial, game/gameNetwork):
#     add_subdirectory(src/client/swgUserInterface/mission)
# The neighbours the screens cannot reach without packages that do not exist yet (CuiMessageBox, the 3d viewer widget, ObjectTemplateList, the container accessors of the
# mission, ClientRegionManager, the game state) go through CuiMissionHost (CuiMissionHost.h); the executable installs a host that forwards to them, until then the default
# host logs UNIMPLEMENTED -- except for the controller messages, which it sends through CuiManagersHost.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_cui_managers swg_client_cui_overlays swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_client_game_object_social
            swg_client_game_object swg_shared_network_messages swg_shared_message_dispatch swg_shared_game_packaging swg_shared_localization swg_shared_unicode
            swg_shared_foundation_core swg_shared_object)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/mission needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_mission STATIC
    CuiMissionFormat.cpp
    CuiMissionHost.cpp
    CuiMissionManager.cpp
    CuiStringIdsMission.cpp
    MissionMessages.cpp
    SwgCuiMissionBrowser.cpp
    SwgCuiMissionBrowserTableModel.cpp
    SwgCuiMissionDetails.cpp
    SwgCuiMissionSetup.cpp)
target_include_directories(swg_client_cui_mission PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_mission PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_mission PUBLIC swg_client_cui_managers swg_client_cui_overlays swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu
    swg_client_game_object_social swg_client_game_object swg_shared_network_messages swg_shared_message_dispatch swg_shared_game_packaging swg_shared_localization
    swg_shared_unicode swg_shared_foundation_core swg_shared_object)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_mission)
elseif(MSVC)
    target_compile_options(swg_client_cui_mission PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
