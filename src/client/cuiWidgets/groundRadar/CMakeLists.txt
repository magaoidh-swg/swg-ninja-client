# cuiWidgets/groundRadar: CuiWidgetGroundRadar, the HUD radar widget (terrain texture quad + compass letters), its loader tag and the
# engine seams it draws through.
if(NOT TARGET swg_client_userinterface)
    message(FATAL_ERROR "src/client/cuiWidgets/groundRadar needs swg_client_userinterface (src/client/userInterface): add it first")
endif()
add_library(swg_client_cui_widget_ground_radar STATIC
    CuiWidgetGroundRadar.cpp
    CuiWidgetGroundRadarHost.cpp
    CuiWidgetGroundRadarSetup.cpp)
target_include_directories(swg_client_cui_widget_ground_radar PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_widget_ground_radar PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_widget_ground_radar PUBLIC swg_client_userinterface swg_client_ui swg_client_graphics_core swg_client_shader swg_shared_math
    swg_shared_foundation_core swg_shared_diagnostics)
if(TARGET swg_client_terrain)
    target_link_libraries(swg_client_cui_widget_ground_radar PUBLIC swg_client_terrain)
endif()
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_widget_ground_radar)
elseif(MSVC)
    target_compile_options(swg_client_cui_widget_ground_radar PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# The real terrain call, kept out of the library above (swg_client_terrain_appearance may not be linked with the game/core stand-in).  Link it where the real terrain is linked.
if(TARGET swg_client_terrain_appearance)
    add_library(swg_client_cui_widget_ground_radar_terrain STATIC CuiWidgetGroundRadarTerrainBinding.cpp)
    target_include_directories(swg_client_cui_widget_ground_radar_terrain PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(swg_client_cui_widget_ground_radar_terrain PUBLIC cxx_std_17)
    target_link_libraries(swg_client_cui_widget_ground_radar_terrain PUBLIC swg_client_cui_widget_ground_radar swg_client_terrain_appearance)
    if(MSVC)
        target_compile_options(swg_client_cui_widget_ground_radar_terrain PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
