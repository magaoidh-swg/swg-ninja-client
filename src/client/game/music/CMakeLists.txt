# swg_client_music -- clientGame's music managers: GameMusicManager (ambient / event music) and PlayerMusicManager (song and particle
# tables).
#
# Standalone:  add_subdirectory(src/client/game/music) after src/client/environment (it reads EnvironmentBlock) and src/client/audio.
# Top-level integration: add_subdirectory(src/client/game/music) right after add_subdirectory(src/client/environment).
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_environment swg_client_audio swg_shared_utility swg_shared_object swg_shared_random swg_shared_file swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/music needs ${dep}: add the src/shared libraries, src/client/audio and src/client/environment first")
    endif()
endforeach()

add_library(swg_client_music STATIC
    MusicExternals.cpp
    GameMusicManager.cpp
    PlayerMusicManager.cpp)
target_include_directories(swg_client_music PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_music PUBLIC
    swg_client_environment swg_client_audio swg_shared_utility swg_shared_object swg_shared_random swg_shared_file swg_shared_foundation_core)
target_compile_features(swg_client_music PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_music PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
