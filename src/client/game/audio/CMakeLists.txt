# swg_client_game_audio_live -- the audio seams of the game libraries bound to clientAudio through the Object -> AudioObject adapter (AudioBindings).
# ObjectAudioAdapter.cpp itself is compiled into swg_client_game_player; this library links it from there.
# Top-level integration: add_subdirectory(src/client/game/audio) after src/client/game/player (and the libraries below).
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_player swg_client_audio swg_client_particle_runtime swg_client_game_client_data_file swg_client_game_dynamics swg_client_game_datapad swg_client_game_ship)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/audio needs ${dep}")
    endif()
endforeach()

add_library(swg_client_game_audio_live STATIC AudioBindings.cpp)
target_include_directories(swg_client_game_audio_live PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_audio_live PUBLIC swg_client_game_player swg_client_audio swg_client_particle_runtime swg_client_game_client_data_file
    swg_client_game_dynamics swg_client_game_datapad swg_client_game_ship)
target_compile_features(swg_client_game_audio_live PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_audio_live PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
