# Tests of the loading screen's pace: its frames are not paced by the frame rate limit ([ClientImprovements] fastLoadingScreen).  Every test name starts
# with "w33_05_" (ctest -R ^w33_05_).  Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w33_05_pace_unit_test  in-process: LoadingScreenPace with the real Clock (a simulated counter), the real HighFrameRate and UIManager's pacing hook --
#                                the loading's limit for every configured limit, the lift and its end at the frame boundaries, the key off / enabled=0 (the v1.0
#                                path), a scene change during a loading, no lift without the original's pacing; a loading through the real Clock: 60 frames of
#                                5 ms take 2 s on the v1.0 path at 30 and 0.3 s improved, while the network pump, the UI clock and the objects' clock keep the v1.0
#                                path's rate per second of real time
get_filename_component(SWG_W3305_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_game_loading_screen_pace AND TARGET swg_shared_foundation_core)
    add_executable(w33_05_pace_unit_test w33_05_pace_unit_test.cpp)
    target_link_libraries(w33_05_pace_unit_test PRIVATE swg_client_game_loading_screen_pace swg_shared_foundation_core swg_client_ui swg_shared_client_improvements)
    target_include_directories(w33_05_pace_unit_test PRIVATE ${SWG_W3305_ROOT}/tests/foundation)
    target_compile_features(w33_05_pace_unit_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w33_05_pace_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    target_compile_definitions(w33_05_pace_unit_test PRIVATE NOMINMAX)
    add_test(NAME w33_05_pace_unit_test COMMAND w33_05_pace_unit_test)
    set_tests_properties(w33_05_pace_unit_test PROPERTIES TIMEOUT 120)
endif()
