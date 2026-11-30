# swg_client_cui_combat -- combat feedback: CuiCombatManager (combat spam lines, consider colour,
# intended target, peace / duel commands, the target finder), MessageQueueCombatSpam, and the draw body of FadingTextAppearance (FlyTextRenderer).
# SwgCuiReticle lives with the HUD screens (src/client/swgUserInterface/hud).
# swg_client_cui_combat_install -- the production bindings (CuiCombatBindings) and CuiCombatActions (CuiCombatManager::install / remove, the twelve
# CuiActions and their dispatcher, the target acquisition, the look-at history): the services of the manager, the text hosts of the prose expansion, the reticle, the
# fly text hook and the seams of the combat HUD / radar.  Separate so the unit tests do not link the game layers.
#
# Top-level integration (after src/client/swgUserInterface/combatHud, radar and cuiGame/overlays, game/combatVisuals, game/command, game/core):
#     add_subdirectory(src/client/cuiGame/combat)
# The client calls CuiCombatBindings::install() once the game is installed.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_cui_text swg_client_cui_overlays swg_client_game_combat_visuals swg_client_ui swg_shared_game_data swg_shared_message_dispatch
            swg_shared_localization swg_shared_unicode swg_shared_object swg_shared_math swg_shared_foundation_core
            swg_client_combat_hud swg_client_hud swg_client_radar swg_client_game_core swg_client_game_object swg_client_game_command
            swg_client_graphics_render swg_client_skeletal_appearance swg_shared_object_dynamics)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/cuiGame/combat needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_combat STATIC
    CuiCombatManager.cpp
    FlyTextRenderer.cpp)
target_include_directories(swg_client_cui_combat PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_combat PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_combat PUBLIC
    swg_client_cui_text swg_client_cui_overlays swg_client_game_combat_visuals swg_client_ui swg_shared_game_data swg_shared_message_dispatch
    swg_shared_localization swg_shared_unicode swg_shared_object swg_shared_math swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_combat)
elseif(MSVC)
    target_compile_options(swg_client_cui_combat PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

add_library(swg_client_cui_combat_install STATIC CuiCombatBindings.cpp CuiCombatActions.cpp)
target_include_directories(swg_client_cui_combat_install PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_combat_install PUBLIC cxx_std_17)
target_compile_definitions(swg_client_cui_combat_install PRIVATE NOMINMAX)   # ShipBitArray.h (CuiCombatActions includes ShipObject.h) uses std::min / max
target_link_libraries(swg_client_cui_combat_install PUBLIC
    swg_client_cui_combat swg_client_combat_hud swg_client_hud swg_client_radar swg_client_game_core swg_client_game_object swg_client_game_command
    swg_client_graphics_render swg_client_skeletal_appearance swg_shared_object swg_shared_object_dynamics
    # CuiCombatActions (the install, the dispatcher, the target selection over the real classes)
    swg_client_cui_settings swg_client_cui_managers swg_client_game_ship swg_client_game_world swg_client_game_object_social swg_client_graphics_core
    swg_shared_diagnostics swg_shared_utility_services swg_shared_message_dispatch swg_shared_math
    # live2: ProsePackageManagerClient's production host
    swg_client_game_community
    # FlyTextRenderer's hide list is CuiChatBubbleManager::objectHasChatBubblesVisible
    swg_client_cui_overlays)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_combat_install)
elseif(MSVC)
    target_compile_options(swg_client_cui_combat_install PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# swg_client_combat_flow_bindings -- the remaining links of the combat flow (ClientController case 0x140 WeaponRanges, the combat
# playback's creature / controller hooks, the command queue's system messages and cmd_err prose, the posture messages and the death sound detach of CreatureObject).
# The client calls CombatFlowBindings::install(config) after CuiCombatBindings::install().
foreach(dep swg_client_game_player swg_client_game_combat_playback swg_client_cui_managers swg_client_cui_text swg_client_game_community swg_client_audio
            swg_shared_game_data swg_shared_game_packaging)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "swg_client_combat_flow_bindings needs ${dep}: add it first")
    endif()
endforeach()
add_library(swg_client_combat_flow_bindings STATIC CombatFlowBindings.cpp)
target_include_directories(swg_client_combat_flow_bindings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_combat_flow_bindings PUBLIC cxx_std_17)
target_link_libraries(swg_client_combat_flow_bindings PUBLIC
    swg_client_game_player swg_client_game_combat_playback swg_client_game_object swg_client_cui_managers swg_client_cui_text swg_client_game_community swg_client_audio
    swg_shared_game_data swg_shared_game_packaging swg_shared_localization swg_shared_unicode)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_combat_flow_bindings)
elseif(MSVC)
    target_compile_options(swg_client_combat_flow_bindings PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
