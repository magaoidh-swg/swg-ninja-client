# Tests of commerce end to end (secure trade, bazaar, vendors, bank).  Every test name starts with "w17_05_" (ctest -R ^w17_05_).  Part of the top-level build:
# add_subdirectory in tests/CMakeLists.txt.
#   w17_05_core3_wire_test    the commerce packets as the Core3 server writes and reads them (Core3Commerce.h: writers and parse sequences that follow Core3's packet classes and
#                             callbacks): the client's secure trade / bazaar messages read with Core3's parse, Core3's packets through ClientSecureTradeManager's
#                             receiver and AuctionManagerClientListener.  No install needed
#   w17_05_flow_unit_test     the command / HUD action / manager step links of the commerce flows
get_filename_component(SWG_W17_05_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_game_commerce AND TARGET swg_shared_network_controller_payloads)
    add_executable(w17_05_core3_wire_test w17_05_core3_wire_test.cpp)
    target_link_libraries(w17_05_core3_wire_test PRIVATE swg_client_game_commerce swg_shared_network_controller_payloads swg_shared_network_messages swg_shared_network
        swg_shared_localization swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w17_05_core3_wire_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W17_05_ROOT}/tests/foundation ${SWG_W17_05_ROOT}/tests/commerceManagers)
    target_compile_definitions(w17_05_core3_wire_test PRIVATE NOMINMAX)
    target_compile_features(w17_05_core3_wire_test PRIVATE cxx_std_17)
    add_test(NAME w17_05_core3_wire_test COMMAND w17_05_core3_wire_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w17_05_core3_wire_test PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(w17_05_core3_wire_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

# the command / HUD action / manager step links of the commerce flows (CommerceFlowBindings.cpp of the screen hosts)
if(TARGET swg_client_screen_hosts)
    add_executable(w17_05_flow_unit_test w17_05_flow_unit_test.cpp)
    target_link_libraries(w17_05_flow_unit_test PRIVATE swg_client_screen_hosts swg_client_swgcui_resource swg_client_game_object swg_client_game_object_template swg_client_ui_menu swg_client_ui_data
        swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w17_05_flow_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W17_05_ROOT}/tests/foundation ${SWG_W17_05_ROOT}/tests/common
        ${SWG_W17_05_ROOT}/tests/clientGraphics ${SWG_W17_05_ROOT}/tests/swgCuiResource ${SWG_W17_05_ROOT}/tests/swgCuiAuction ${SWG_W17_05_ROOT}/tests/commerceManagers)
    target_compile_definitions(w17_05_flow_unit_test PRIVATE NOMINMAX)
    target_compile_features(w17_05_flow_unit_test PRIVATE cxx_std_17)
    add_test(NAME w17_05_flow_unit_test COMMAND w17_05_flow_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w17_05_flow_unit_test PROPERTIES TIMEOUT 300)
    if(MSVC)
        target_compile_options(w17_05_flow_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
