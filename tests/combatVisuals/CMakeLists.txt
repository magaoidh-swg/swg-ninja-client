# Combat visuals tests.  Added by the top-level tests/CMakeLists.txt; needs src/client/game/combatVisuals.
#   combatvis_install_test  the client integration (CombatVisualsInstall): the special move effect through the real GameScheduler / TimerObject /
#                           AppearanceTemplateList / CombatSpecialMoveVisualData, and the lightsaber / Bloom bindings.  Synthetic data only.
cmake_minimum_required(VERSION 3.16)
if(NOT TARGET swg_client_game_combat_visuals)
    message(STATUS "tests/combatVisuals: swg_client_game_combat_visuals not configured -- skipped")
    return()
endif()

get_filename_component(SWG_CV_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_game_combat_visuals_install)
    add_executable(combatvis_install_test combatvis_install_test.cpp)
    target_link_libraries(combatvis_install_test PRIVATE swg_client_game_combat_visuals swg_client_game_combat_visuals_install)
    target_include_directories(combatvis_install_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CV_ROOT}/tests/foundation ${SWG_CV_ROOT}/tests/playback ${SWG_CV_ROOT}/tests/effect)
    target_compile_features(combatvis_install_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(combatvis_install_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME combatvis_install_test COMMAND combatvis_install_test)
    set_tests_properties(combatvis_install_test PROPERTIES TIMEOUT 120)
endif()
