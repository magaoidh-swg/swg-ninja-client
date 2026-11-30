# Tests of the mission terminal and image designer remainders.  Every test name starts with "w21_03_" (ctest -R ^w21_03_).  Part of the test build: tests/CMakeLists.txt add_subdirectory.
#   w21_03_core3_wire_test         the mission terminal and image designer messages as the Core3 server reads and writes them (readers / writers written from Core3's packet classes):
#                                  ImageDesignChange / Reject read back with ImageDesignData::parse, the ImageDesignStartMessage, MissionListRequest / Accept / Abort, the accept and
#                                  abort responses, the empty PopulateMissionBrowserMessage
#   w21_03_image_designer_flow_test  Core3's ImageDesignStartMessage through the controller dispatch, the action registry, the HUD action and the new route to the open designer /
#                                  recipient window (the whole chain of the executable on a recording workspace), the session and the first message the designer sends
#   w21_03_designer_base_test      the designer window on the real SwgCuiAvatarCustomizationBase with synthetic species tables behind the real CustomizationManager: the groups
#                                  and tabs of the doll's species, the hair group visit, the skill-mod black out of the sliders, the slider change and the revert
get_filename_component(SWG_W21_03_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

# ---- the Core3 wire test: the mission and image designer libraries and the message libraries only
if(TARGET swg_client_cui_mission AND TARGET swg_client_swgcui_image_designer)
    add_executable(w21_03_core3_wire_test w21_03_core3_wire_test.cpp)
    target_link_libraries(w21_03_core3_wire_test PRIVATE swg_client_cui_mission swg_client_swgcui_image_designer swg_client_game_object_social swg_client_game_object_template
        swg_shared_network_messages swg_shared_network_messages_world)
    target_include_directories(w21_03_core3_wire_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W21_03_ROOT}/tests/foundation)
    target_compile_features(w21_03_core3_wire_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w21_03_core3_wire_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w21_03_core3_wire_test COMMAND w21_03_core3_wire_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w21_03_core3_wire_test PROPERTIES TIMEOUT 120)
endif()

# the designer on the real base class with customization tables: the link of the unit test
if(TARGET swg_client_swgcui_image_designer AND TARGET swg_client_game_object_template)
    add_executable(w21_03_designer_base_test w21_03_designer_base_test.cpp)
    target_link_libraries(w21_03_designer_base_test PRIVATE swg_client_swgcui_image_designer swg_client_game_image_designer swg_client_game_object_template
        swg_shared_object swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics swg_shared_random swg_shared_game_customization swg_shared_customization_data)
    target_include_directories(w21_03_designer_base_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W21_03_ROOT}/tests/imageDesigner ${SWG_W21_03_ROOT}/tests/foundation)
    target_compile_features(w21_03_designer_base_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w21_03_designer_base_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w21_03_designer_base_test COMMAND w21_03_designer_base_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w21_03_designer_base_test PROPERTIES TIMEOUT 120)
endif()

# ---- the flow test: the link recipe of tests/w19_04 (the screen hosts' libraries first, then the executable's own libraries, with the application's ClientGameHosts.cpp compiled in:
# it fixes which copy of sharedFile satisfies the Iff symbols)
if(TARGET SwgClient AND TARGET swg_client_screen_hosts AND TARGET swg_client_player_message_bindings AND TARGET swg_client_swgcui_image_designer)
    set(SWG_W21_03_LIBS swg_client_screen_hosts swg_client_player_message_bindings swg_client_swgcui_image_designer swg_client_game_image_designer swg_client_game_player
        swg_client_game_command swg_client_game_object swg_client_game_object_template swg_client_game_ship swg_client_cui_managers swg_client_cui_settings swg_client_cui_combat
        swg_client_cui_chat swg_client_cui_community swg_client_swgcui_core swg_shared_network_messages swg_shared_network_messages_commerce swg_shared_game_data swg_shared_game_packaging
        swg_shared_localization swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics swg_shared_object swg_shared_container swg_shared_foundation)
    foreach(extra swg_client_ground_hud_bindings swg_client_cui_chat_screens_bindings)
        if(TARGET ${extra})
            list(APPEND SWG_W21_03_LIBS ${extra})
        endif()
    endforeach()
    set(SWG_W21_03_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W21_03_ROOT}/tests/imageDesigner ${SWG_W21_03_ROOT}/tests/w18_02 ${SWG_W21_03_ROOT}/tests/w17_03 ${SWG_W21_03_ROOT}/tests/foundation
        ${SWG_W21_03_ROOT}/tests/common ${SWG_W21_03_ROOT}/src/client/cuiGame/hosts ${SWG_W21_03_ROOT}/src/client/swgUserInterface/core
        ${SWG_W21_03_ROOT}/src/game/client/application/SwgClient)
    add_executable(w21_03_image_designer_flow_test w21_03_image_designer_flow_test.cpp ${SWG_W21_03_ROOT}/src/game/client/application/SwgClient/ClientGameHosts.cpp)
    target_link_libraries(w21_03_image_designer_flow_test PRIVATE ${SWG_W21_03_LIBS} $<TARGET_PROPERTY:SwgClient,LINK_LIBRARIES>)
    target_include_directories(w21_03_image_designer_flow_test PRIVATE ${SWG_W21_03_INCLUDES})
    target_compile_definitions(w21_03_image_designer_flow_test PRIVATE NOMINMAX)
    target_compile_features(w21_03_image_designer_flow_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w21_03_image_designer_flow_test PRIVATE /W4 /wd4458 /wd4121 /D_CRT_SECURE_NO_WARNINGS /utf-8)
        target_link_options(w21_03_image_designer_flow_test PRIVATE /DEBUG)   # a pdb in Release: CrashTrace names the function of an access violation
    endif()
    add_test(NAME w21_03_image_designer_flow_test COMMAND w21_03_image_designer_flow_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w21_03_image_designer_flow_test PROPERTIES TIMEOUT 300)
endif()
