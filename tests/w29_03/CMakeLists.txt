# tests: space weapons, missiles and countermeasures.  One regex selects them: ctest -R "^w29_03_".
#   w29_03_ship_damage_test   the server's ShipDamageMessage (controller message 0x3f5) through the production binding: the damage indicator's transceiver
#                             (CuiDamageManager::handleShipDamage) and the combat music attacker (GameMusicManager::startCombatMusic); and the live
#                             path: Core3-format ObjControllerMessage bytes -> ObjControllerMessage unpack -> ControllerWireBridge::makeQueueData -> a real
#                             PlayerShipController::handleMessage on a ShipObject (the engine environment of tests/w23_05/W2305Support.h)
if(TARGET swg_client_space_hud_bindings AND TARGET swg_client_music AND TARGET swg_client_game_spaceControl AND TARGET swg_client_cui_space_navigation
   AND TARGET swg_client_screen_hosts)
    get_filename_component(SWG_W2903_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
    add_executable(w29_03_ship_damage_test w29_03_ship_damage_test.cpp)
    target_link_libraries(w29_03_ship_damage_test PRIVATE swg_client_space_hud_bindings swg_client_music swg_client_game_spaceControl swg_client_cui_space_navigation
        swg_client_screen_hosts swg_client_game_object swg_client_game_object_template swg_client_game_command swg_shared_game_data swg_shared_utility swg_shared_file
        swg_shared_config swg_shared_diagnostics)
    target_include_directories(w29_03_ship_damage_test PRIVATE ${SWG_W2903_ROOT}/tests/foundation ${SWG_W2903_ROOT}/tests/common ${SWG_W2903_ROOT}/tests/clientGraphics
        ${SWG_W2903_ROOT}/tests/w23_05)
    target_compile_features(w29_03_ship_damage_test PRIVATE cxx_std_17)
    target_compile_definitions(w29_03_ship_damage_test PRIVATE NOMINMAX)
    target_link_options(w29_03_ship_damage_test PRIVATE /MAP)
    if(MSVC)
        target_compile_options(w29_03_ship_damage_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w29_03_ship_damage_test COMMAND w29_03_ship_damage_test)
    set_tests_properties(w29_03_ship_damage_test PROPERTIES TIMEOUT 120)
endif()
