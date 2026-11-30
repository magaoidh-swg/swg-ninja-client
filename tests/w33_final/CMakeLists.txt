# The throttle key at high frame rates.  Every test name starts with "w33_final_" (ctest -R ^w33_final_).
#   w33_final_throttle_ramp_test  the throttle key's repeat of the real PlayerShipController (realAlter) at 60 / 120 / 144 / 240 frames a second on the
#                                  improved path opens the throttle as the v1.0 path does at the original's 30 (within one frame of the original's pacing); at 30
#                                  and 20 bit for bit the v1.0 path; the v1.0 path at 144 as the twin
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W33F_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_game_spaceControl AND TARGET swg_client_cui_space_navigation AND TARGET swg_client_screen_hosts)
    add_executable(w33_final_throttle_ramp_test w33_final_throttle_ramp_test.cpp)
    target_link_libraries(w33_final_throttle_ramp_test PRIVATE swg_client_cui_space_navigation swg_client_game_spaceControl swg_client_screen_hosts swg_client_game_object
        swg_client_game_object_template swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w33_final_throttle_ramp_test PRIVATE ${SWG_W33F_ROOT}/tests/w23_05 ${SWG_W33F_ROOT}/tests/foundation ${SWG_W33F_ROOT}/tests/common
        ${SWG_W33F_ROOT}/tests/clientGraphics)
    target_compile_features(w33_final_throttle_ramp_test PRIVATE cxx_std_17)
    target_compile_definitions(w33_final_throttle_ramp_test PRIVATE NOMINMAX)
    target_link_options(w33_final_throttle_ramp_test PRIVATE /MAP)
    if(MSVC)
        target_compile_options(w33_final_throttle_ramp_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w33_final_throttle_ramp_test COMMAND w33_final_throttle_ramp_test)
    set_tests_properties(w33_final_throttle_ramp_test PROPERTIES TIMEOUT 120)
endif()
