# swg_client_game_space_combat -- the space branches of the scene receiver
# (GroundScene::receiveMessage: SpaceSceneReceiver), the Missile and Countermeasure
# objects, ShipProjectile, SpaceDeath and the bindings of the SpaceManagersExternals seams (SpaceCombatInstall).
# Top-level integration (after src/client/game/spaceControl, src/client/game/spaceVisuals, src/client/game/combat, src/client/game/core):
#     add_subdirectory(src/client/game/spaceManagers/spaceCombat)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_space_managers swg_client_game_spaceControl swg_client_game_space_visuals swg_client_game_ship swg_client_game_combat_actions
            swg_client_game_world swg_client_render_world swg_client_game_effect swg_client_particle_runtime swg_client_game_core swg_client_game_camera
            swg_client_graphics_core swg_client_object_special swg_client_music swg_client_game_player swg_client_audio swg_client_game_game_network
            swg_client_game_commerce swg_client_game_community swg_client_game_client_data_file swg_shared_collision_world swg_shared_ioWin swg_shared_message_dispatch swg_shared_network_messages_world
            swg_shared_object swg_shared_math swg_shared_random swg_shared_utility swg_shared_diagnostics)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/spaceManagers/spaceCombat needs ${dep}: add it to the top-level CMakeLists first")
    endif()
endforeach()

add_library(swg_client_game_space_combat STATIC
    SpaceCombatExternals.cpp
    Missile.cpp
    Countermeasure.cpp
    ShipProjectile.cpp
    SpaceDeath.cpp
    SpaceSceneReceiver.cpp
    SpaceCombatInstall.cpp
    ShipObjectEffectsBackend.cpp    # the engine / booster / glow / contrail / fly by effects of ShipObjectEffects
    ShipDebrisSplit.cpp             # ShipObject::splitShipComponent (the pieces of a destroyed ship)
    ShipObjectDestructionSequence.cpp)   # ShipObjectDestruction (the timed destruction of a capital ship)
target_include_directories(swg_client_game_space_combat PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_space_combat PUBLIC
    swg_client_game_space_managers swg_client_game_spaceControl swg_client_game_space_visuals swg_client_game_ship swg_client_game_combat_actions
    swg_client_game_world swg_client_render_world swg_client_game_effect swg_client_particle_runtime swg_client_game_core swg_client_game_camera
    swg_client_graphics_core swg_client_object_special swg_client_music swg_client_game_player swg_client_audio swg_client_game_game_network
    swg_client_game_commerce swg_client_game_community swg_client_game_client_data_file swg_shared_collision_world swg_shared_ioWin swg_shared_message_dispatch swg_shared_network_messages_world
    swg_shared_object swg_shared_math swg_shared_random swg_shared_utility swg_shared_diagnostics)
target_compile_features(swg_client_game_space_combat PUBLIC cxx_std_17)
if(MSVC)
    # /wd4458: the callback-owner parameter name of src/shared/autoDelta/AutoDelta{Map,Set,Vector}.h (not owned by this package) hides a member
    target_compile_definitions(swg_client_game_space_combat PRIVATE NOMINMAX)
    target_compile_options(swg_client_game_space_combat PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
