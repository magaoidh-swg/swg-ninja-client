# swg_client_game_space_managers -- clientGame space combat managers: SpacePreloadedAssetManager,
# ShipTargetAppearanceManager, CollisionCallbacks, ShipWeaponGroupManager, ShipWeaponGroupsForShip and
# ShipWeaponGroup, ClientAsteroidManager, FormManagerClient, MissileManager and
# ProjectileManager.
# The Missile / Countermeasure / ShipProjectile objects, ShipController, Game::getPlayerPath and ConfigClientGame are reached through SpaceManagersExternals
# (ContainerInterface::getTopmostContainer and the PortalPropertyTemplateList fetch are hooks too, with the real code as their defaults).
# Top-level integration (after src/client/game/ship, game/gameNetwork, game/music, game/effect, game/command, shared/game/player, shared/game/space, shared/collision):
#     add_subdirectory(src/client/game/spaceManagers)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_ship swg_client_game_game_network swg_client_music swg_client_game_effect swg_client_game_command swg_client_game_dynamics swg_client_audio
            swg_client_directInput swg_shared_game_player swg_shared_game_space swg_shared_collision swg_shared_object_dynamics swg_client_game_object swg_shared_random
            swg_shared_utility swg_shared_object swg_shared_object_template swg_shared_message_dispatch swg_shared_network_messages_world swg_shared_diagnostics)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/spaceManagers needs ${dep}: add it to the top-level CMakeLists first")
    endif()
endforeach()

add_library(swg_client_game_space_managers STATIC
    SpaceManagersExternals.cpp
    ShipWeaponGroup.cpp
    ShipWeaponGroupsForShip.cpp
    ShipWeaponGroupManager.cpp
    ShipTargetAppearanceManager.cpp
    CollisionCallbacks.cpp
    MissileManager.cpp
    ProjectileManager.cpp
    ClientAsteroidManager.cpp
    FormManagerClient.cpp
    SpacePreloadedAssetManager.cpp
    AutoCommManager.cpp           # the automatic station comm
    SpaceManagersInstall.cpp)
target_include_directories(swg_client_game_space_managers PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_space_managers PUBLIC
    swg_client_game_ship swg_client_game_game_network swg_client_music swg_client_game_effect swg_client_game_command swg_client_game_dynamics swg_client_audio
    swg_client_directInput swg_shared_game_player swg_shared_game_space swg_shared_collision swg_shared_object_dynamics swg_client_game_object swg_shared_random
    swg_shared_utility swg_shared_object swg_shared_object_template swg_shared_message_dispatch swg_shared_network_messages_world swg_shared_diagnostics
    swg_shared_math swg_shared_foundation_core swg_shared_unicode swg_shared_file)
target_compile_features(swg_client_game_space_managers PUBLIC cxx_std_17)
if(MSVC)
    # /wd4458: the callback-owner parameter name of src/shared/autoDelta/AutoDelta{Map,Set,Vector}.h (not owned by this package) hides a member
    target_compile_options(swg_client_game_space_managers PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
