# swg_client_cui_space_navigation -- the space navigation screens:
#   SwgCuiHyperspaceMap  (WS_HyperspaceMap -> /space.hyperspace)
#   SwgCuiSpaceZoneMap  (WS_SpaceZoneMap -> /space.ZoneMap) with SwgCuiSpaceZoneMapNamespace::PaletteResetCallback
#   SwgCuiCommandParserNebula ("/nebula")
#   SwgCuiSpaceNavigationSetup (the registrations, the window manager spawns, the HUD router branches)
# Integration (top level): add_subdirectory(src/client/swgUserInterface/space/navigation) after src/client/game/spaceVisuals + spaceControl, swgUserInterface/datapad and chat, cuiGame/settings,
# cuiGame/managers, cuiGame/overlays, cuiWidgets3d and before swgUserInterface/core; swg_client_swgcui_core links it and SwgCuiMediatorFactorySetup::install calls
# SwgCuiSpaceNavigationSetup::installMediators().
cmake_minimum_required(VERSION 3.16)

set(SWG_NAV_DEPS swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_client_cui_widgets3d swg_client_game_space_visuals swg_client_game_spaceControl
    swg_client_game_ship swg_client_game_core swg_client_game_object swg_client_game_command swg_client_cui_managers swg_client_cui_settings swg_client_hud swg_client_cui_overlays
    swg_client_cui_datapad swg_client_cui_chat swg_shared_game_space swg_shared_utility_services swg_shared_unicode swg_shared_foundation_core)
foreach(dep ${SWG_NAV_DEPS})
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/space/navigation needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_space_navigation STATIC
    SwgCuiCommandParserNebula.cpp
    SwgCuiHyperspaceMap.cpp
    SwgCuiSpaceNavigationSetup.cpp
    SwgCuiSpaceZoneMap.cpp)
target_include_directories(swg_client_cui_space_navigation PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_space_navigation PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_space_navigation PUBLIC ${SWG_NAV_DEPS})
target_compile_definitions(swg_client_cui_space_navigation PRIVATE NOMINMAX)   # ShipBitArray.h uses std::numeric_limits<T>::max()
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_space_navigation)
elseif(MSVC)
    target_compile_options(swg_client_cui_space_navigation PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /utf-8)
endif()
