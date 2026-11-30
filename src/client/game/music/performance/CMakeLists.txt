# swg_client_game_performance -- the player performance part of clientGame's PlayerMusicManager:
#   PlayerMusicManager::ParticleSystem, PlayerMusicManager::Musician and the band logic of PlayerMusicManager
#   (alter, queueFlourish, startPerformance, stopPerformance, checkStatus, startMusic, nextFrame ...).
# It sits above swg_client_music (the song / particle tables) because it works on CreatureObject, the particle runtime and the object audio adapter.
#
# Standalone:  add_subdirectory(src/client/game/music/performance) after src/client/game/music, src/client/game/object and src/client/game/player.
# Top-level integration: add_subdirectory(src/client/game/music/performance) right after add_subdirectory(src/client/game/player).
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_music swg_client_game_object swg_client_game_player swg_client_audio swg_client_particle_runtime swg_client_render_world
            swg_client_skeletal_appearance swg_shared_object swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/music/performance needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_game_performance STATIC
    PerformanceExternals.cpp
    PlayerMusicManagerParticleSystem.cpp
    PlayerMusicManagerMusician.cpp
    PlayerMusicManagerPerformance.cpp)
target_include_directories(swg_client_game_performance PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_performance PUBLIC
    swg_client_music swg_client_game_object swg_client_game_player swg_client_audio swg_client_particle_runtime swg_client_render_world
    swg_client_skeletal_appearance swg_shared_object swg_shared_foundation_core)
target_compile_features(swg_client_game_performance PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_performance PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
