# swg_client_space_radar_group -- the space radar (SwgCuiSpaceRadar + its action, SwgCuiSpaceRadarPlanar / Spherical / Spherical2 and their
# blip panes), the space group window (SwgCuiSpaceGroup), the ship system fly out page (SwgCuiSpaceFlyOutPage), the launch into space window (SwgCuiSpaceGroupLaunch) with the
# GroupManager launch invitation (GroupSpaceLaunch), the formation assignment window (SwgCuiSpaceAssignPlayerFormation), the space comm window (SwgCuiSpaceConversation) and the
# registration of the three workspace windows (SpaceRadarGroupSetup).
# Integration (top level): add_subdirectory(src/client/swgUserInterface/space/radarGroup) after src/client/swgUserInterface/misc/droidCommand and before
# src/client/swgUserInterface/core; swg_client_swgcui_core links it and SwgCuiMediatorFactorySetup::install calls SpaceRadarGroupSetup::installMediators().
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_userinterface swg_client_ui swg_client_hud swg_client_game_core swg_client_game_object swg_client_game_object_social swg_client_game_ship
            swg_client_game_spaceControl swg_client_game_player swg_client_game_game_network swg_client_game_command swg_client_game_community swg_client_cui_settings
            swg_client_cui_overlays swg_client_cui_text swg_client_radar swg_client_cui_widget_ground_radar swg_client_cui_travel swg_client_toolbar swg_client_cui_widgets3d swg_client_cui_managers swg_client_skeletal_appearance
            swg_client_swgcui_space_hud swg_client_game_space_visuals swg_shared_game_player swg_shared_object swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/space/radarGroup needs ${dep}: add the src/shared subdirectories, src/client and the screen libraries first")
    endif()
endforeach()

add_library(swg_client_space_radar_group STATIC
    GroupSpaceLaunch.cpp
    SpaceRadarBlip.cpp
    SpaceRadarGroupSetup.cpp
    SpaceRadarServices.cpp
    SwgCuiSpaceAssignPlayerFormation.cpp
    SwgCuiSpaceConversation.cpp
    SwgCuiSpaceFlyOutPage.cpp
    SwgCuiSpaceGroup.cpp
    SwgCuiSpaceGroupLaunch.cpp
    SwgCuiSpaceRadar.cpp
    SwgCuiSpaceRadarPlanar.cpp
    SwgCuiSpaceRadarSpherical.cpp
    SwgCuiSpaceRadarSphericalBlipPane.cpp
    SwgCuiSpaceRadarSpherical2.cpp
    SwgCuiSpaceRadarSpherical2BlipPane.cpp
    UIGBuffer.cpp)
target_include_directories(swg_client_space_radar_group PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_space_radar_group PUBLIC cxx_std_17)
target_link_libraries(swg_client_space_radar_group PUBLIC
    swg_client_userinterface swg_client_ui swg_client_hud swg_client_game_core swg_client_game_object swg_client_game_object_social swg_client_game_ship
    swg_client_game_spaceControl swg_client_game_player swg_client_game_game_network swg_client_game_command swg_client_game_community swg_client_cui_settings
    swg_client_cui_overlays swg_client_cui_text swg_client_radar swg_client_cui_widget_ground_radar swg_client_cui_travel swg_client_toolbar swg_client_cui_widgets3d swg_client_cui_managers swg_client_skeletal_appearance
    swg_client_swgcui_space_hud swg_client_game_space_visuals   # SpaceHud::registerHudMediator, SpaceTargetBracketOverlay::setTargetId
    swg_shared_game_player swg_shared_object swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_foundation_core)
target_compile_definitions(swg_client_space_radar_group PRIVATE NOMINMAX)   # ShipBitArray.h (ShipObject.h) uses std::numeric_limits<>::max()
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_space_radar_group)
elseif(MSVC)
    target_compile_options(swg_client_space_radar_group PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
