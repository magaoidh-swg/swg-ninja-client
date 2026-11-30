# swg_client_game_combat_playback -- ClientCombatPlaybackManager: the combat manager data
# (combat/combat_manager.iff) loader, the variable fillers and script selectors, ClientCombatActionInfo and handleCombatAction.
#
# Top-level integration (after src/client/game/playback and src/client/skeletalAnimation/appearance):
#     add_subdirectory(src/client/game/combatPlayback)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_skeletal_appearance swg_client_animation swg_client_game_playback swg_client_game_object swg_shared_object swg_shared_foundation_core swg_shared_file swg_shared_random swg_shared_config)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/combatPlayback needs ${dep}: add src/client, src/client/animation, src/client/game/playback and src/client/skeletalAnimation/appearance first")
    endif()
endforeach()

add_library(swg_client_game_combat_playback STATIC
    ClientCombatActionInfo.cpp
    CombatPlaybackExternals.cpp
    ClientCombatPlaybackManager.cpp)
target_include_directories(swg_client_game_combat_playback PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_combat_playback PUBLIC
    swg_client_skeletal_appearance swg_client_game_playback swg_client_animation swg_client_game_object swg_shared_object swg_shared_random swg_shared_config swg_shared_foundation_core swg_shared_file)
target_compile_features(swg_client_game_combat_playback PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_combat_playback PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
