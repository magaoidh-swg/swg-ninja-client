# swg_client_game_combat_visuals -- the clientGame combat visuals that do not need the HUD:
#   CombatSpecialMoveVisualData (combat/special_move_visuals.iff), Bloom (the glow post process),
#   LightsaberAppearanceTemplate / LightsaberAppearance / LightsaberCollisionManager.
#
# Top-level integration (after src/shared/foundation, src/shared/file, src/shared/utility/services and the client graphics libraries):
#     add_subdirectory(src/client/game/combatVisuals)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_foundation_core swg_shared_file swg_shared_config swg_shared_utility_services swg_client_graphics_core swg_client_shader
            swg_shared_object swg_shared_collision swg_shared_customization_data swg_shared_random swg_shared_math
            swg_client_object swg_client_game_object swg_client_audio swg_client_game_effect swg_client_game_client_data_file swg_client_render_world)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/combatVisuals needs ${dep}")
    endif()
endforeach()

add_library(swg_client_game_combat_visuals STATIC
    CombatSpecialMoveVisualData.cpp
    Bloom.cpp
    LightsaberExternals.cpp
    LightsaberAppearanceTemplate.cpp
    LightsaberAppearance.cpp
    LightsaberCollisionManager.cpp
    FadingTextAppearance.cpp)
target_include_directories(swg_client_game_combat_visuals PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_combat_visuals PUBLIC
    swg_client_game_client_data_file swg_client_game_effect swg_client_game_object swg_client_object swg_client_render_world swg_client_audio
    swg_client_graphics_core swg_client_shader swg_shared_unicode swg_shared_customization_data swg_shared_object swg_shared_collision swg_shared_random swg_shared_math
    swg_shared_utility_services swg_shared_config swg_shared_foundation_core swg_shared_file)
target_compile_features(swg_client_game_combat_visuals PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_combat_visuals PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# The integration of the package into the client (SetupClientGame / GroundScene / CuiIoWin::draw / the combat playback seam), a separate library so the package's
# own tests do not link the client layers it binds to.
add_library(swg_client_game_combat_visuals_install STATIC CombatVisualsInstall.cpp)
target_include_directories(swg_client_game_combat_visuals_install PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_combat_visuals_install PUBLIC
    swg_client_game_combat_visuals swg_client_game_combat_playback swg_client_object_special swg_client_game_player swg_client_userinterface
    swg_shared_game_packaging swg_client_render_world swg_client_audio swg_shared_object)
target_compile_features(swg_client_game_combat_visuals_install PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_combat_visuals_install PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# the x87 blocks of this library as ml64 routines on x64 (cmake/SwgClientX87.cmake; nothing on x86)
if(TARGET swg_client_game_combat_visuals)
    swg_use_client_x87(swg_client_game_combat_visuals)
endif()
