# Tests of the combat visuals: the remaining ground combat playback actions -- GrenadeLob, HomingTarget, WaitForBolt, FaceTarget, ChangeScale, ArcTarget,
# AlignToHardpoint, StartTrails / StopTrails -- and their bindings.  Every test name starts with "w20_01_" (ctest -R ^w20_01_).
# Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w20_01_actions_test        the actions on real objects / scripts / templates (synthetic skeleton, synthetic .pst) with expectations derived by hand
get_filename_component(SWG_W20_01_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_game_combat_actions OR NOT TARGET swg_client_skeletal_appearance OR NOT TARGET swg_client_particle_runtime)
    message(STATUS "tests/w20_01: swg_client_game_combat_actions / swg_client_skeletal_appearance / swg_client_particle_runtime not configured -- skipped")
    return()
endif()

set(SWG_W20_01_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W20_01_ROOT}/tests/foundation ${SWG_W20_01_ROOT}/tests/playback ${SWG_W20_01_ROOT}/tests/effect
    ${SWG_W20_01_ROOT}/tests/skeletalAnimation ${SWG_W20_01_ROOT}/tests/common ${SWG_W20_01_ROOT}/tests/clientGraphics)
set(SWG_W20_01_LIBS swg_client_game_combat_actions swg_client_game_effect swg_client_game_playback swg_client_animation swg_client_skeletal_appearance
    swg_client_particle_runtime swg_client_particle_template swg_shared_utility swg_shared_diagnostics)

add_executable(w20_01_actions_test w20_01_actions_test.cpp)
target_link_libraries(w20_01_actions_test PRIVATE ${SWG_W20_01_LIBS})
target_include_directories(w20_01_actions_test PRIVATE ${SWG_W20_01_INCLUDES})
target_compile_definitions(w20_01_actions_test PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_compile_features(w20_01_actions_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w20_01_actions_test PRIVATE /W4 /wd4458 /utf-8)
    target_link_options(w20_01_actions_test PRIVATE /MAP)
endif()
add_test(NAME w20_01_actions_test COMMAND w20_01_actions_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w20_01_actions_test PROPERTIES TIMEOUT 300)
