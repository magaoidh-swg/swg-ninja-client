# Message routing audit tests: the routing audit behind the "no receiver" diagnostic, the user supplied encrypt passes that feed the net status window's
# bandwidth, and the controller messages 0x140 / 0x22b / 0x22c.  One ctest regex selects them all:  ^w17_07_
#   w17_07_audit_test        GameMessageAudit: the generated tables (crc of every name, the original's receivers), classify() over synthetic receivers (emitter, MessageManager,
#                            static callback, the connection itself, the router's roles incl. parse only and scene gating), the log lines and tallies
#   w17_07_live_path_test    a login server, a connection server and a task server (Services) on 127.0.0.1 against GameNetwork with compression negotiated: the diagnostic is
#                            silent for the messages the client consumes (login phase, permissions, lag answers, CmdStartScene ...), names a message only the original acts on, and
#                            the NetworkHandler byte totals CombatHud::NetStats reads advance (bandwidth in / out)
#   w17_07_codec_test        the UserSuppliedPasses of UdpCodec: the bytes on the wire are identical with and without the ManagerHandler passes, and the handler's counters take the
#                            lengths the original adds
#   w17_07_receivers_test    ClientController::handleMessage 0x140 / 0x22b / 0x22c over the hook chain, the LaunchBrowserMessage branch of the scene receiver
cmake_minimum_required(VERSION 3.16)

get_filename_component(SWG_W1707_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
enable_testing()

set(SWG_W1707_OPTIONS /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /D_WINSOCK_DEPRECATED_NO_WARNINGS /utf-8)

function(swg_w1707_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE ${ARGN})
    target_include_directories(${name} PRIVATE ${SWG_W1707_ROOT}/tests/foundation)
    if(MSVC)
        target_compile_options(${name} PRIVATE ${SWG_W1707_OPTIONS})
    endif()
endfunction()

if(TARGET swg_client_game_game_network AND TARGET swg_client_game_network AND TARGET swg_shared_network_connection)
    swg_w1707_test(w17_07_audit_test swg_client_game_game_network swg_client_game_network swg_shared_network_messages swg_shared_network_connection ws2_32)
    add_test(NAME w17_07_audit_test COMMAND w17_07_audit_test)
    set_tests_properties(w17_07_audit_test PROPERTIES TIMEOUT 120)

    # CombatHudNetStats.cpp is compiled into the test (its only dependency is NetworkHandler): the UI library it lives in is not needed to read the totals
    swg_w1707_test(w17_07_live_path_test swg_client_game_game_network swg_client_game_network swg_shared_network_messages swg_shared_network_connection ws2_32)
    target_sources(w17_07_live_path_test PRIVATE ${SWG_W1707_ROOT}/src/client/swgUserInterface/combatHud/CombatHudNetStats.cpp)
    target_include_directories(w17_07_live_path_test PRIVATE ${SWG_W1707_ROOT}/src/client/swgUserInterface/combatHud)
    add_test(NAME w17_07_live_path_test COMMAND w17_07_live_path_test)
    set_tests_properties(w17_07_live_path_test PROPERTIES TIMEOUT 300)

    swg_w1707_test(w17_07_codec_test swg_shared_network_connection swg_shared_network_messages ws2_32)
    add_test(NAME w17_07_codec_test COMMAND w17_07_codec_test)
    set_tests_properties(w17_07_codec_test PROPERTIES TIMEOUT 120)
endif()

# the controller cases and the scene receiver branch
if(TARGET swg_client_ground_hud_bindings AND TARGET swg_client_game_object AND TARGET swg_client_game_object_template AND TARGET swg_client_game_core)
    swg_w1707_test(w17_07_receivers_test swg_client_ground_hud_bindings swg_client_game_object swg_client_game_object_template swg_client_game_core
        swg_shared_localization swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w17_07_receivers_test PRIVATE ${SWG_W1707_ROOT}/tests/hud ${SWG_W1707_ROOT}/tests/cuiCore ${SWG_W1707_ROOT}/tests/ui ${SWG_W1707_ROOT}/tests/common ${SWG_W1707_ROOT}/tests/clientGraphics)
    target_compile_definitions(w17_07_receivers_test PRIVATE NOMINMAX)
    add_test(NAME w17_07_receivers_test COMMAND w17_07_receivers_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w17_07_receivers_test PROPERTIES TIMEOUT 180)
endif()
