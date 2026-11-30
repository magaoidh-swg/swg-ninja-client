# swg_client_game_effect -- the clientGame client effect system: ClientEffectTemplate (.cef), ClientEffectTemplateList, ClientEffect / PositionClientEffect /
# ObjectClientEffect, ClientEffectManager and ClientEventManager.
#
# Top-level integration (after src/client, src/client/particle/runtime and src/client/game/playback):
#     add_subdirectory(src/client/game/effect)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_object swg_shared_math swg_shared_foundation_core swg_shared_file swg_shared_random swg_shared_collision_floor
            swg_client_game_world swg_client_game_camera swg_client_render_world swg_client_particle_runtime swg_client_audio swg_client_directInput)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/effect needs ${dep}: add src/client, src/client/particle/runtime and the src/shared libraries first")
    endif()
endforeach()

add_library(swg_client_game_effect STATIC
    ClientEffectExternals.cpp
    ClientEffectTemplate.cpp
    ClientEffectTemplateList.cpp
    ClientEffect.cpp
    ClientEffectManager.cpp
    ClientEventManager.cpp)
target_include_directories(swg_client_game_effect PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_effect PUBLIC
    swg_client_game_world swg_client_game_camera swg_client_render_world swg_client_particle_runtime swg_client_audio swg_client_directInput
    swg_shared_collision_floor swg_shared_object swg_shared_math swg_shared_random swg_shared_foundation_core swg_shared_file)
target_compile_features(swg_client_game_effect PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_effect PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
