# Tests of the start location window.  Select with: ctest -R ^w26_06_
#   w26_06_start_location_test  the controller messages 0x1fc / 0x1fd (StartingLocationsReceived / StartingLocationSelectionResult) through PlayerMessageBindings: the page
#                               "AvatarLocation2" opens with the locations (unpacked from Core3-format bytes) and the ground HUD is hidden, the selection sends newbieSelectStartingLocation, the server's answer reaches the page
if(TARGET swg_client_player_message_bindings AND TARGET swg_client_swgcui_creation AND TARGET swg_client_swgcui_core)
    get_filename_component(SWG_W2606_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
    add_executable(w26_06_start_location_test w26_06_start_location_test.cpp)
    target_link_libraries(w26_06_start_location_test PRIVATE swg_client_player_message_bindings swg_client_swgcui_creation swg_client_swgcui_core swg_client_ground_hud_bindings swg_shared_network_controller_payloads swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w26_06_start_location_test PRIVATE ${SWG_W2606_ROOT}/tests/swgCuiCreation ${SWG_W2606_ROOT}/tests/foundation)
    if(MSVC)
        target_compile_options(w26_06_start_location_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w26_06_start_location_test COMMAND w26_06_start_location_test)
    set_tests_properties(w26_06_start_location_test PROPERTIES TIMEOUT 120)
endif()
