# swg_client_game_space_visuals -- clientGame space scene visuals: NebulaManagerClient with ClientNebula, NebulaVisualQuad, NebulaVisualQuadShaderGroup and
# NebulaShellShaderPrimitive, the space DustAppearance and the ZoneMapObject (the hyperspace / zone map with its dynamic object markers).
# The seams to the space terrain appearance, the preferences and the audio object adapter are SpaceVisualsExternals.
# Top-level integration (after src/client/game/ship, src/client/game/effect, src/client/game/camera, src/client/game/world, src/client/particle/runtime, src/client/directInput,
# src/shared/game/space):   add_subdirectory(src/client/game/spaceVisuals)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_ship swg_client_game_effect swg_client_game_camera swg_client_game_world swg_client_game_core swg_client_game_object swg_client_particle_runtime
            swg_client_directInput swg_client_audio swg_client_render_world swg_client_graphics_core swg_client_object swg_shared_game_space swg_shared_object swg_shared_math
            swg_shared_random swg_shared_foundation_core swg_shared_network_messages_world)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/spaceVisuals needs ${dep}: add it to the top-level CMakeLists first")
    endif()
endforeach()

add_library(swg_client_game_space_visuals STATIC
    SpaceVisualsExternals.cpp
    NebulaVisualQuad.cpp
    NebulaVisualQuadShaderGroup.cpp
    NebulaShellShaderPrimitive.cpp
    ClientNebula.cpp
    NebulaManagerClient.cpp
    DustAppearance.cpp
    ZoneMapSpaceStationTable.cpp
    ZoneMapObject.cpp)
target_include_directories(swg_client_game_space_visuals PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_space_visuals PUBLIC
    swg_client_game_ship swg_client_game_effect swg_client_game_camera swg_client_game_world swg_client_game_core swg_client_game_object swg_client_particle_runtime
    swg_client_directInput swg_client_audio swg_client_render_world swg_client_graphics_core swg_client_object swg_shared_game_space swg_shared_object swg_shared_math
    swg_shared_random swg_shared_foundation_core swg_shared_network_messages_world)
if(TARGET swg_client_game_game_network)
    target_link_libraries(swg_client_game_space_visuals PUBLIC swg_client_game_game_network)
endif()
target_compile_features(swg_client_game_space_visuals PUBLIC cxx_std_17)
if(MSVC)
    # /wd4458: the callback-owner parameter name of src/shared/autoDelta headers (not owned by this package) hides a member
    target_compile_definitions(swg_client_game_space_visuals PRIVATE NOMINMAX)
    target_compile_options(swg_client_game_space_visuals PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# space-hud-core: SpaceTargetBracketOverlay, the ship target indicator GroundScene::drawOverlays draws through its +0xd4
# object.  The group colours need GroupObject (src/client/game/objectSocial), the option "showTargetStatusForAllShips" CurrentUserOptionManager.
target_sources(swg_client_game_space_visuals PRIVATE SpaceTargetBracketOverlay.cpp)
foreach(dep swg_client_game_object_social swg_shared_utility_services swg_shared_diagnostics swg_client_shader)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/spaceVisuals (SpaceTargetBracketOverlay) needs ${dep}")
    endif()
endforeach()
target_link_libraries(swg_client_game_space_visuals PUBLIC swg_client_game_object_social swg_shared_utility_services swg_shared_diagnostics swg_client_shader)
