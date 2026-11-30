# Tests of the work against stutters during play.  Every test name starts with "w33_04_" (ctest -R ^w33_04_).
#   w33_04_frame_stutter_test   the measurement: FrameStutter (src/shared/frameStutter) with the real performance counter -- frames of known lengths counted over
#                               50 / 100 / 250 ms, play and loading apart, the steps and the scopes of a frame, the "[stutter]" line over the threshold, other threads
#   w33_04_smooth_play_test     the parts of [ClientImprovements] smoothPlay against their v1.0 paths in one process: the asynchronous loader's callback time budget
#                               (the real worker on an in-memory file system), the UI string keys' thread cache (the same answers, faster), the run time probe's
#                               asynchronous samples (the frame that takes one stays short, the same fields and log line)
cmake_minimum_required(VERSION 3.16)

function(swg_w3304_warnings target)
    if(COMMAND swg_target_warnings)
        swg_target_warnings(${target})
    elseif(MSVC)
        target_compile_options(${target} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    target_compile_definitions(${target} PRIVATE NOMINMAX)
endfunction()

if(TARGET swg_shared_frame_stutter)
    add_executable(w33_04_frame_stutter_test w33_04_frame_stutter_test.cpp)
    target_link_libraries(w33_04_frame_stutter_test PRIVATE swg_shared_frame_stutter)
    swg_w3304_warnings(w33_04_frame_stutter_test)
    add_test(NAME w33_04_frame_stutter_test COMMAND w33_04_frame_stutter_test)
    set_tests_properties(w33_04_frame_stutter_test PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
endif()

if(TARGET swg_shared_asynchronous_loader AND TARGET swg_client_ui AND TARGET swg_shared_runtime_probe)
    add_executable(w33_04_smooth_play_test w33_04_smooth_play_test.cpp)
    target_link_libraries(w33_04_smooth_play_test PRIVATE swg_shared_asynchronous_loader swg_client_ui swg_shared_runtime_probe swg_shared_foundation_core swg_shared_debug)
    swg_w3304_warnings(w33_04_smooth_play_test)
    add_test(NAME w33_04_smooth_play_test COMMAND w33_04_smooth_play_test)
    set_tests_properties(w33_04_smooth_play_test PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
endif()
