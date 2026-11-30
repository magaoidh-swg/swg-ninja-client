# swg_client_combat_hud -- the combat HUD screens: SwgCuiTargets (+ SwgCuiTargetsAction), SwgCuiAllTargets /
# SwgCuiAllTargetsGround (+ the MyRenderer page), SwgCuiCombatQueue (+ SwgCuiCombatQueueAction), SwgCuiIncap, SwgCuiSystemMessage, SwgCuiNetStatus, the throughput
# sample the NetStatus window shows (Game::updateNetworkStatistics) and the seams to the neighbouring libraries (CombatHudHost).
foreach(dep swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_client_hud swg_client_swgcui_login swg_client_game_command
            swg_client_game_object swg_client_game_community swg_client_cui_managers swg_shared_message_dispatch swg_shared_localization swg_shared_game_data
            swg_shared_network_connection)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/combatHud needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_combat_hud STATIC
    CombatHudHost.cpp
    CombatHudNetStats.cpp
    CombatHudSetup.cpp
    SwgCuiAllTargets.cpp
    SwgCuiCombatQueue.cpp
    SwgCuiIncap.cpp
    SwgCuiNetStatus.cpp
    SwgCuiSystemMessage.cpp
    SwgCuiTargets.cpp)
target_include_directories(swg_client_combat_hud PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_combat_hud PUBLIC cxx_std_17)
target_link_libraries(swg_client_combat_hud PUBLIC
    swg_client_hud swg_client_swgcui_login swg_client_userinterface swg_client_ui_menu swg_client_ui_data swg_client_ui
    swg_client_game_command swg_client_game_object swg_client_game_community swg_client_cui_managers
    swg_shared_message_dispatch swg_shared_network_connection swg_shared_localization swg_shared_game_data swg_shared_math swg_shared_unicode
    swg_shared_foundation_core swg_shared_diagnostics)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_combat_hud)
elseif(MSVC)
    target_compile_options(swg_client_combat_hud PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
