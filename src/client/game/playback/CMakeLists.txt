# swg_client_game_playback -- clientGame playback action templates (UseLightning, ThrowSword, ... 20 .pst action tags), the GamePlaybackScript entry
# points and the GamePlaybackServices seam to the object layer.
# Needs swg_client_animation (src/client/animation) and the src/shared libraries.
#
# Top-level integration (after add_subdirectory(src/client/animation)):
#     add_subdirectory(src/client/game/playback)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_animation swg_shared_object swg_shared_foundation_core swg_shared_file swg_shared_math)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/playback needs ${dep}: add src/client/animation and the src/shared libraries first")
    endif()
endforeach()

add_library(swg_client_game_playback STATIC
    GamePlaybackServices.cpp
    UnreconstructedGameAction.cpp
    GamePlaybackScript.cpp
    SetupClientGamePlayback.cpp
    AlignToHardpointActionTemplate.cpp
    ArcTargetActionTemplate.cpp
    ChangePostureActionTemplate.cpp
    ChangeScaleActionTemplate.cpp
    CloneWeaponActionTemplate.cpp
    FaceTargetActionTemplate.cpp
    FireProjectileActionTemplate.cpp
    FireSetupActionTemplate.cpp
    FireTurretActionTemplate.cpp
    GrenadeLobActionTemplate.cpp
    HardpointTargetActionTemplate.cpp
    HomingTargetActionTemplate.cpp
    PlayParticleSystemActionTemplate.cpp
    PlaySkeletalAnimationActionTemplate.cpp
    StartTrailsActionTemplate.cpp
    StopTrailsActionTemplate.cpp
    TemporaryAttachedObjectActionTemplate.cpp
    ThrowSwordActionTemplate.cpp
    UseLightningActionTemplate.cpp
    WaitForBoltActionTemplate.cpp)
target_include_directories(swg_client_game_playback PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_playback PUBLIC swg_client_animation swg_shared_object swg_shared_math swg_shared_foundation_core swg_shared_file)
target_compile_features(swg_client_game_playback PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_playback PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
