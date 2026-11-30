# swg_client_cui_travel -- the travel terminal window: SwgCuiTicketPurchase (planet / travel point selection, price, round trip,
# the purchaseTicket / launchIntoSpace commands), the SwgCuiTravelHost seams, and SwgCuiTravelSetup (the factory registrations of "WS_TicketPurchase" and "PopupHelp", the
# CuiPopupHelp host seams, the EnterTicketPurchaseModeMessage follow-up).  CuiPopupHelp / CuiPopupHelpData themselves are part of swg_client_userinterface (src/client/userInterface).
#
# Integration (top level, after src/client/swgUserInterface/toolbar and hud, cuiGame/managers, shared/game/data and shared/network/messages/world):
#     add_subdirectory(src/client/swgUserInterface/travel)
# and SwgCuiMediatorFactorySetup::install calls SwgCuiTravelSetup::installMediators().  The neighbours that are not reconstructed (the scheduler of the offline answers, the space
# group launch window) go through SwgCuiTravelHost; the game and network side goes through CuiManagersHost.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_cui_managers swg_client_hud swg_client_toolbar swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_shared_game_data
            swg_shared_network_messages_world swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/travel needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_travel STATIC
    SwgCuiTicketPurchase.cpp
    SwgCuiTravelHost.cpp
    SwgCuiTravelSetup.cpp)
target_include_directories(swg_client_cui_travel PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_travel PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_travel PUBLIC swg_client_cui_managers swg_client_hud swg_client_toolbar swg_client_userinterface swg_client_ui swg_client_ui_data
    swg_client_ui_menu swg_shared_game_data swg_shared_network_messages_world swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_foundation_core)
# CuiPreferences::getShowPopupHelp (cuiGame/settings is added after this directory; the name resolves at generate time)
target_link_libraries(swg_client_cui_travel PUBLIC swg_client_cui_settings)
if(TARGET swg_shared_terrain_appearance)
    target_link_libraries(swg_client_cui_travel PUBLIC swg_shared_terrain_appearance)
    target_compile_definitions(swg_client_cui_travel PRIVATE SWG_TRAVEL_HAS_TERRAIN)
endif()
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_travel)
elseif(MSVC)
    target_compile_options(swg_client_cui_travel PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
