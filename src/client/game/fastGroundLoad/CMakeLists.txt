# swg_client_game_fast_ground_load: the work of a ground scene's loading costs less time ([ClientImprovements] fastGroundLoad) and the
# measurement of where that work goes (FastGroundLoad.h).  Game::install and GroundScene (src/client/game/core) call it.
# ORIGINAL DESIGN: an improvement of the reconstructed client, no original counterpart.
cmake_minimum_required(VERSION 3.16)

add_library(swg_client_game_fast_ground_load STATIC FastGroundLoad.cpp)
target_include_directories(swg_client_game_fast_ground_load PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# the [ClientImprovements] reader, the shared switch and workers (GroundLoadWork), the cache list (CachedFileManager), the collision buckets' statistics, the
# scopes and the sampling profiler of the run time probe (the measurement), Log (debug)
target_link_libraries(swg_client_game_fast_ground_load PUBLIC swg_shared_client_improvements swg_shared_ground_load_work swg_shared_utility_services swg_shared_collision
    swg_shared_frame_stutter swg_shared_runtime_probe swg_shared_config swg_shared_debug)
target_compile_features(swg_client_game_fast_ground_load PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_fast_ground_load PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
