# swg_client_game_loading_screen_pace: the loading screen's frames are not paced by the frame rate limit ([ClientImprovements]
# fastLoadingScreen, fastLoadingScreenFrameRate) while the original's 30 frames a second pacing of keeps the per-frame systems' real-time rhythm, and the
# measurement of where the loading frames spend their time (LoadingScreenPace.h).  Game::runGameLoopOnce and GroundScene (src/client/game/core) call it.
# ORIGINAL DESIGN: an improvement of the reconstructed client, no original counterpart.
cmake_minimum_required(VERSION 3.16)

add_library(swg_client_game_loading_screen_pace STATIC LoadingScreenPace.cpp)
target_include_directories(swg_client_game_loading_screen_pace PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# Clock / HighFrameRate (foundation core), the [ClientImprovements] reader, UIManager's update pacing (the UI library), Log (debug)
target_link_libraries(swg_client_game_loading_screen_pace PUBLIC swg_shared_foundation_core swg_shared_client_improvements swg_client_ui swg_shared_config swg_shared_debug)
target_compile_features(swg_client_game_loading_screen_pace PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_loading_screen_pace PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
