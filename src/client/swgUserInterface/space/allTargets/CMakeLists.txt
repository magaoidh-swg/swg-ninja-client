# swg_client_swgcui_space_targets -- SwgCuiAllTargetsSpace, the target screen of the space HUD (page "AllTargets": the gun convergence
# point that moves the screen centre, the virtual joystick trail, the target lead indicator, the waypoint indicators, the turret target arrows, the damage direction
# arrows, the missile acquisition and variable reticle circles) on top of SwgCuiAllTargets, and the arithmetic SpaceAllTargetsMath.h.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_combat_hud swg_client_swgcui_space_hud swg_client_game_core swg_client_game_object swg_client_game_ship swg_client_game_spaceControl
            swg_client_game_space_managers swg_client_cui_settings swg_client_cui_text swg_client_cui_overlays swg_client_userinterface swg_client_ui
            swg_client_graphics_core swg_client_shader swg_shared_object swg_shared_message_dispatch swg_shared_diagnostics swg_shared_math swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/space/allTargets needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_swgcui_space_targets STATIC
    SwgCuiAllTargetsSpace.cpp)
target_include_directories(swg_client_swgcui_space_targets PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_swgcui_space_targets PUBLIC cxx_std_17)
target_link_libraries(swg_client_swgcui_space_targets PUBLIC
    swg_client_combat_hud swg_client_swgcui_space_hud swg_client_game_core swg_client_game_object swg_client_game_ship swg_client_game_spaceControl
    swg_client_game_space_managers swg_client_cui_settings swg_client_cui_text swg_client_cui_overlays swg_client_userinterface swg_client_ui
    swg_client_graphics_core swg_client_shader swg_shared_object swg_shared_message_dispatch swg_shared_diagnostics swg_shared_math swg_shared_foundation_core)
target_compile_definitions(swg_client_swgcui_space_targets PRIVATE NOMINMAX)   # ShipBitArray.h (ShipObject.h) uses std::numeric_limits<>::max()
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_swgcui_space_targets)
elseif(MSVC)
    target_compile_options(swg_client_swgcui_space_targets PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
