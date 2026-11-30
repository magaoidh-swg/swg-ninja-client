# tests: the debug flags GroundScene::install registers.  Every test name starts with "w29_07_" (ctest -R ^w29_07_).
#   w29_07_ground_scene_debug_flags_test  GroundScene::install registers the seven ClientGame debug flags with DebugFlags in the original's names / sections
#                                          and each takes its initial value from the configuration file
if(TARGET swg_client_game_core AND TARGET swg_shared_diagnostics AND TARGET swg_shared_config)
    add_executable(w29_07_ground_scene_debug_flags_test w29_07_ground_scene_debug_flags_test.cpp)
    target_link_libraries(w29_07_ground_scene_debug_flags_test PRIVATE swg_client_game_core swg_shared_diagnostics swg_shared_config swg_shared_utility_services)
    target_compile_features(w29_07_ground_scene_debug_flags_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w29_07_ground_scene_debug_flags_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w29_07_ground_scene_debug_flags_test COMMAND w29_07_ground_scene_debug_flags_test)
    set_tests_properties(w29_07_ground_scene_debug_flags_test PROPERTIES TIMEOUT 300)
endif()
