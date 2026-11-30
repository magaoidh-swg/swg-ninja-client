# swgUserInterface/radar: SwgCuiGroundRadar (the HUD ground radar mediator, its action, the per planet range limits and the settings),
# SwgCuiGroundRadar::BlipPane (blips, brackets, rings, tooltip hit list), SwgCuiGroundRadar::WaypointPane (the edge arrows) and the two colour helpers they need
# (CuiGameColorManager::findTypeForObject, CuiUtils::convertColor).
if(NOT TARGET swg_client_cui_widget_ground_radar)
    message(FATAL_ERROR "src/client/swgUserInterface/radar needs swg_client_cui_widget_ground_radar (src/client/cuiWidgets/groundRadar): add it first")
endif()
add_library(swg_client_radar STATIC
    SwgCuiGroundRadar.cpp
    SwgCuiGroundRadarBlipPane.cpp
    SwgCuiGroundRadarColors.cpp
    OverheadMapHost.cpp
    SwgCuiGroundRadarHost.cpp
    SwgCuiGroundRadarWaypointPane.cpp)
target_include_directories(swg_client_radar PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_radar PUBLIC cxx_std_17)
target_link_libraries(swg_client_radar PUBLIC swg_client_cui_widget_ground_radar swg_client_userinterface swg_client_hud swg_client_ui swg_client_game_core swg_client_game_world
    swg_client_game_residual swg_client_cui_overlays swg_client_game_camera swg_client_game_datapad swg_client_object_special swg_client_graphics_core swg_client_shader  # OverheadMapHost (the overhead map draw)
    swg_client_game_object swg_client_game_object_social swg_client_game_community swg_client_cui_text swg_shared_utility swg_shared_object swg_shared_math
    swg_shared_localization swg_shared_foundation_core swg_shared_diagnostics)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_radar)
elseif(MSVC)
    target_compile_options(swg_client_radar PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
