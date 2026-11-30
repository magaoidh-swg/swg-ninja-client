# Tests of the space runtime bindings.  Every test name starts with "w30_02_" (ctest -R ^w30_02_).
#   w30_02_unit_test  the barrel recoil over the object tree, the bindings of SpaceRuntimeStubBindings, the sphere sweep on a real world of colliders, the CUI system
#                           message hosts of the ship and the space controllers
# The camera attachment flag is checked in tests/playerControl (player_control_unit_test, testCameraBinding).
get_filename_component(SWG_W3002_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_game_core AND TARGET swg_client_screen_hosts AND TARGET swg_shared_collision_world)
    add_executable(w30_02_unit_test w30_02_unit_test.cpp)
    target_link_libraries(w30_02_unit_test PRIVATE swg_client_game_core swg_client_screen_hosts swg_client_game_space_combat swg_client_game_spaceControl swg_client_game_ship
        swg_client_game_dynamics swg_shared_collision_world swg_shared_config swg_shared_file)
    target_include_directories(w30_02_unit_test PRIVATE ${SWG_W3002_ROOT}/tests/foundation)
    target_compile_features(w30_02_unit_test PRIVATE cxx_std_17)
    target_compile_definitions(w30_02_unit_test PRIVATE NOMINMAX)
    if(MSVC)
        target_compile_options(w30_02_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w30_02_unit_test COMMAND w30_02_unit_test)
    set_tests_properties(w30_02_unit_test PROPERTIES TIMEOUT 300)
endif()
