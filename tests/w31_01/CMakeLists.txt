# Tests of the high frame rate improvement (smooth high frame rates with the original's real-time game behaviour).  Every test name starts
# with "w31_01_" (ctest -R ^w31_01_).  Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w31_01_pacing_unit_test     the [ClientImprovements] keys and the Clock's limit of a run (chooseFrameRateLimit), the frames of the original's 30 frames a
#                               second pacing (OriginalPacing, Clock::update ->
#                               HighFrameRate), the UI pacing hooks and the frame time override, the per-frame smoothing factor, the improved limiter against
#                               the original one on a simulated counter, the frame probe
#   w31_01_ui_timing_unit_test  the real UIManager / UIClock / opacity and colour effectors and a viewer-like per-frame listener driven by the real Clock: the
#                               improved path at 60 / 120 / 144 / 300 frames a second gives the original's durations at 30 within a frame; the v1.0 path at 144
#                               (the twin) runs the effectors twice as fast and the fade 2.3 times as slow
#   w31_01_transform_timing_test  the real PlayerCreatureController: the DataTransform messages at 60 / 120 / 144 frames a second on the improved path have the
#                               count, kinds and 0.2 s intervals of the original's 30 frames a second; the v1.0 path at 120 is the twin
get_filename_component(SWG_W3101_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

function(swg_w3101_warnings target)
    if(COMMAND swg_target_warnings)
        swg_target_warnings(${target})
    elseif(MSVC)
        target_compile_options(${target} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    target_compile_definitions(${target} PRIVATE NOMINMAX)
endfunction()

# ---- the improvement's pieces (no client) ----------------------------------------------------------------------------------------------------------------------------
if(TARGET swg_shared_foundation_core)
    add_executable(w31_01_pacing_unit_test w31_01_pacing_unit_test.cpp)
    target_link_libraries(w31_01_pacing_unit_test PRIVATE swg_shared_foundation_core)
    target_include_directories(w31_01_pacing_unit_test PRIVATE ${SWG_W3101_ROOT}/tests/foundation)
    swg_w3101_warnings(w31_01_pacing_unit_test)
    add_test(NAME w31_01_pacing_unit_test COMMAND w31_01_pacing_unit_test)
    set_tests_properties(w31_01_pacing_unit_test PROPERTIES TIMEOUT 120)
endif()

if(TARGET swg_client_ui AND TARGET swg_shared_foundation_core)
    add_executable(w31_01_ui_timing_unit_test w31_01_ui_timing_unit_test.cpp)
    target_link_libraries(w31_01_ui_timing_unit_test PRIVATE swg_client_ui swg_shared_foundation_core)
    target_include_directories(w31_01_ui_timing_unit_test PRIVATE ${SWG_W3101_ROOT}/tests/foundation)
    swg_w3101_warnings(w31_01_ui_timing_unit_test)
    add_test(NAME w31_01_ui_timing_unit_test COMMAND w31_01_ui_timing_unit_test)
    set_tests_properties(w31_01_ui_timing_unit_test PROPERTIES TIMEOUT 120)
endif()

if(TARGET swg_client_game_player AND TARGET swg_client_game_object_template)
    add_executable(w31_01_transform_timing_test w31_01_transform_timing_test.cpp)
    target_link_libraries(w31_01_transform_timing_test PRIVATE swg_client_game_player swg_client_game_object_template swg_shared_game_packaging)
    target_include_directories(w31_01_transform_timing_test PRIVATE ${SWG_W3101_ROOT}/tests/foundation)
    swg_w3101_warnings(w31_01_transform_timing_test)
    if(MSVC)
        target_compile_options(w31_01_transform_timing_test PRIVATE /wd4458)
    endif()
    add_test(NAME w31_01_transform_timing_test COMMAND w31_01_transform_timing_test)
    set_tests_properties(w31_01_transform_timing_test PROPERTIES TIMEOUT 120)
endif()
