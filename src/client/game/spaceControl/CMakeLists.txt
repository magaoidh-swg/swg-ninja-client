# swg_client_game_spaceControl -- the space controllers, cockpit / turret / fly-by cameras, hyperspace stages, space targeting and space death.
# Classes: DroidProgramSizeManager, ShipComponentPowerEffectsManagerClient, ShipHitEffectsManagerClient, HyperspaceIoWin and its
# stages, SpaceTargetBracketOverlay, CockpitCamera, ShipCockpitFrame, ClientShipTargeting,
# SpaceDeath, the ShipController family, ShipTurretCamera, FlyByCamera and ClientShipObjectInterface.
# Top-level integration (after src/client/game/ship, src/client/game/player, src/client/game/gameNetwork, src/client/game/effect, src/client/game/command and
# src/shared/game/player):     add_subdirectory(src/client/game/spaceControl)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_ship swg_client_game_player swg_client_game_game_network swg_client_game_effect swg_client_game_command swg_client_audio
            swg_client_userinterface swg_shared_game_player swg_shared_game_space swg_shared_game_ship swg_shared_collision_world swg_shared_network_messages_world
            swg_shared_utility swg_shared_math swg_shared_object swg_client_shader_primitive_set swg_client_game_world swg_client_game_camera swg_client_graphics_core
            swg_client_game_object_social swg_client_game_residual)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/spaceControl needs ${dep}: add it to the top-level CMakeLists first")
    endif()
endforeach()

add_library(swg_client_game_spaceControl STATIC
    SpaceControlExternals.cpp
    ClientShipObjectInterface.cpp
    ShipController.cpp
    RemoteShipController.cpp
    PlayerShipTurretController.cpp
    PlayerShipController.cpp
    PlayerShipControllerAlter.cpp
    PlayerShipControllerAutopilot.cpp
    ShipHitEffectsManagerClient.cpp
    ShipComponentPowerEffectsManagerClient.cpp
    ClientShipTargeting.cpp
    SpaceControlBinding.cpp
    CockpitCameraDampener.cpp
    CockpitCamera.cpp
    ShipTurretCamera.cpp
    FlyByCamera.cpp
    HyperspaceStages.cpp)
target_include_directories(swg_client_game_spaceControl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_spaceControl PUBLIC
    swg_client_game_ship swg_client_game_player swg_client_game_game_network swg_client_game_effect swg_client_game_command swg_client_audio swg_client_userinterface
    swg_shared_game_player swg_shared_game_space swg_shared_game_ship swg_shared_collision_world swg_shared_network_messages_world swg_shared_utility swg_shared_math
    swg_shared_object swg_client_shader_primitive_set swg_client_game_world swg_client_game_camera swg_client_graphics_core swg_client_game_object_social
    swg_client_game_residual)   # DroidProgramSizeManager: the class
target_compile_features(swg_client_game_spaceControl PUBLIC cxx_std_17)
if(MSVC)
    # /wd4458: the callback-owner parameter name of src/shared/autoDelta/AutoDelta{Map,Set,Vector}.h (not owned by this package) hides a member
    target_compile_options(swg_client_game_spaceControl PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /utf-8)
endif()
