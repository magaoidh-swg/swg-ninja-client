# swg_client_game_fire_turret -- the object part of FireTurretActionTemplate::update, bound into GamePlaybackServices
# (the installation's TurretObject fires at the defender, TurretObject::fire).
# Top-level integration (after src/client/game/playback, src/client/game/object and src/client/game/structure):
#     add_subdirectory(src/client/game/combatPlayback/turret)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_playback swg_client_game_structure swg_client_game_object swg_shared_object)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/combatPlayback/turret needs ${dep}: add it to the top-level CMakeLists first")
    endif()
endforeach()

add_library(swg_client_game_fire_turret STATIC FireTurretBinding.cpp)
target_include_directories(swg_client_game_fire_turret PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_fire_turret PUBLIC swg_client_game_playback swg_client_game_structure swg_client_game_object swg_shared_object)
target_compile_features(swg_client_game_fire_turret PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_fire_turret PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
