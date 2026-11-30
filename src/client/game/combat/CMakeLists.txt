# swg_client_game_combat_actions -- the runtime classes of the combat playback actions and the ground projectiles:
#   PlaySkeletalAnimationAction, PlayParticleSystemAction, HardpointTargetAction, UseLightningAction, ThrowSwordAction, TemporaryAttachedObjectAction, FireProjectileAction
#   (+ the update bodies of FireProjectileActionTemplate / FireSetupActionTemplate / CloneWeaponActionTemplate) and Projectile / NonTrackingProjectile / TrackingProjectile.
#
# Top-level integration (after src/client/game/player, which holds the Object -> AudioObject adapter, and src/client/game/playback / effect / object):
#     add_subdirectory(src/client/game/combat)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_object_special swg_client_game_camera swg_client_game_playback swg_client_game_combat_playback swg_client_animation swg_client_game_object swg_client_game_effect swg_client_game_world swg_client_audio swg_client_render_world
            swg_client_particle_runtime swg_client_skeletal_appearance swg_client_animation_controller swg_client_object swg_client_game_player swg_client_game_dynamics
            swg_client_game_object_template swg_shared_object_dynamics swg_client_particle_template swg_shared_terrain_appearance swg_shared_object swg_shared_object_template swg_shared_math swg_shared_random swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/combat needs ${dep}: add src/client/game/player and the libraries before it first")
    endif()
endforeach()

add_library(swg_client_game_combat_actions STATIC
    CombatActionSupport.cpp
    PlaySkeletalAnimationAction.cpp
    PlayParticleSystemAction.cpp
    HardpointTargetAction.cpp
    UseLightningAction.cpp
    TemporaryAttachedObjectAction.cpp
    ThrowSwordAction.cpp
    FireProjectileAction.cpp
    CombatFireHooks.cpp
    Projectile.cpp
    NonTrackingProjectile.cpp
    TrackingProjectile.cpp
    # the remaining ground combat actions
    GrenadeLobAction.cpp
    HomingTargetAction.cpp
    WaitForBoltAction.cpp
    FaceTargetAction.cpp
    ChangeScaleAction.cpp
    ArcTargetAction.cpp
    AlignToHardpointAction.cpp
    StartTrailsAction.cpp
    CombatActionBindings.cpp)
target_include_directories(swg_client_game_combat_actions PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_combat_actions PUBLIC
    swg_client_object_special swg_client_game_camera swg_client_game_playback swg_client_game_combat_playback swg_client_animation swg_client_game_object swg_client_game_effect swg_client_game_world swg_client_audio swg_client_render_world
    swg_client_particle_runtime swg_client_particle_template swg_client_skeletal_appearance swg_client_animation_controller swg_client_object swg_client_game_player swg_client_game_dynamics swg_client_game_object_template swg_shared_object_dynamics swg_shared_terrain_appearance
    swg_shared_object swg_shared_object_template swg_shared_math swg_shared_random swg_shared_foundation_core)
target_compile_features(swg_client_game_combat_actions PUBLIC cxx_std_17)
if(MSVC)
    # /wd4458: the callback-owner parameter name of src/shared/autoDelta/AutoDelta{Map,Set,Vector}.h (pulled in through CreatureObject.h) hides a member
    target_compile_options(swg_client_game_combat_actions PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
