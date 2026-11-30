# swg_client_cui_ship_management -- the ship management windows SwgCuiShipView ("WS_ShipView"), SwgCuiShipChoose ("WS_ShipChoose"),
# SwgCuiShipComponentManagement ("WS_ShipComponentManagement"), SwgCuiShipComponentDetail ("WS_ShipComponentDetail") and
# SwgCuiWeaponGroupAssignment ("WS_WeaponGroupAssignment"), the string constants of their translation units (SwgCuiShipStrings), the host seam
# (SwgCuiShipManagementHost) and the registration / window action hooks (SwgCuiShipManagementSetup).
# Integration (top level): add_subdirectory(src/client/swgUserInterface/chat/ship) and add_subdirectory(src/client/swgUserInterface/space) after
# src/client/swgUserInterface/misc/droidCommand and before src/client/swgUserInterface/core; swg_client_swgcui_core links it and SwgCuiMediatorFactorySetup::install calls
# SwgCuiShipManagementSetup::installMediators().
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_toolbar swg_client_cui_dialogs swg_client_cui_widgets3d swg_client_cui_settings swg_client_cui_managers
            swg_client_cui_travel swg_client_cui_chat swg_client_cui_ship_parsers swg_client_cui_widget_ground_radar swg_client_game_object swg_client_game_object_social swg_client_game_ship
            swg_client_game_space_managers swg_client_game_datapad swg_client_game_command swg_client_game_core swg_shared_game_ship swg_shared_message_dispatch swg_shared_localization
            swg_shared_unicode swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/space needs ${dep}: add the src/shared subdirectories, src/client and the screen libraries first")
    endif()
endforeach()

add_library(swg_client_cui_ship_management STATIC
    SwgCuiShipChoose.cpp
    SwgCuiShipComponentDetail.cpp
    SwgCuiShipComponentManagement.cpp
    SwgCuiShipManagementHost.cpp
    SwgCuiShipManagementSetup.cpp
    SwgCuiShipStrings.cpp
    SwgCuiShipView.cpp
    SwgCuiWeaponGroupAssignment.cpp)
target_include_directories(swg_client_cui_ship_management PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_ship_management PUBLIC cxx_std_17)
target_compile_definitions(swg_client_cui_ship_management PRIVATE NOMINMAX)   # windows.h arrives through GameNetwork.h / Audio.h
target_link_libraries(swg_client_cui_ship_management PUBLIC
    swg_client_cui_ship_parsers
    swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_toolbar swg_client_cui_dialogs swg_client_cui_widgets3d swg_client_cui_settings swg_client_cui_managers
    swg_client_cui_travel swg_client_cui_chat swg_client_cui_widget_ground_radar swg_client_game_object swg_client_game_object_social swg_client_game_ship swg_client_game_space_managers
    swg_client_game_datapad swg_client_game_command swg_client_game_core swg_shared_game_ship swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_ship_management)
elseif(MSVC)
    target_compile_options(swg_client_cui_ship_management PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
