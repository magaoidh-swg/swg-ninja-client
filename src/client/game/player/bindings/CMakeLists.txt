# swg_client_player_message_bindings -- binds the receivers of the server messages PlayerCreatureController::handleMessage dispatches
# (PlayerMessageExternals) and the creature buff hooks of CreatureController::handleMessage to the managers of the user interface layer.
# A library of its own so that the application (CuiRuntime::install) and w9_02_bindings_test link the same code.  After swgUserInterface/mission + examine + character + hud,
# game/commerce + crafting + datapad + player, cuiGame/managers + overlays + combat (the combat spam receiver).
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_combat_actions swg_client_game_player swg_client_cui_mission swg_client_examine swg_client_cui_character swg_client_hud swg_client_game_commerce swg_client_game_crafting
            swg_client_game_datapad swg_client_cui_managers swg_client_cui_overlays swg_client_toolbar swg_client_swgcui_image_designer swg_client_cui_combat swg_client_swgcui_resource swg_client_swgcui_creation swg_client_swgcui_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/player/bindings needs ${dep}")
    endif()
endforeach()

add_library(swg_client_player_message_bindings STATIC PlayerMessageBindings.cpp)
target_include_directories(swg_client_player_message_bindings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_player_message_bindings PUBLIC swg_client_game_combat_actions swg_client_game_player swg_client_cui_mission swg_client_examine swg_client_cui_character swg_client_hud
    swg_client_game_commerce swg_client_game_crafting swg_client_game_datapad swg_client_cui_managers swg_client_cui_overlays swg_client_toolbar swg_client_swgcui_image_designer swg_client_cui_combat swg_client_swgcui_resource
    swg_client_swgcui_creation swg_client_swgcui_core)   # SwgCuiHudFactory (the start location page hides the HUD); SwgCuiBiographyEdit::emitBiographyRetrieved (the editor is one of the four receivers of the BiographyRetrieved transceiver)
target_compile_features(swg_client_player_message_bindings PUBLIC cxx_std_17)
swg_target_warnings(swg_client_player_message_bindings)
