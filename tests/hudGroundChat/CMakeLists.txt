# Ground HUD shell and chat window tests.  Every test name starts with "w8_21_" (ctest -R ^w8_21_).
#   w8_21_command_parser_test   SwgCuiCommandParserDefault (command table, alias table / file / execution, text output) and CuiChatParserStrategy
#   w8_21_chat_window_test      SwgCuiChatWindowMediator (page binding, default tabs, spatial chat routing into the output, the command line, collapse)
#   w8_21_status_hud_test       SwgCuiMfdStatusBar layout maths, SwgCuiStatusGround, SwgCuiHud / SwgCuiHudGround (page binding, picking, selection boxes, target keys)
get_filename_component(SWG_W821_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
function(swg_w821_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE ${ARGN} swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W821_ROOT}/tests/foundation)
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(${name} PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endfunction()

if(TARGET swg_client_cui_chat)
    swg_w821_test(w8_21_command_parser_test swg_client_cui_chat)
    swg_w821_test(w8_21_chat_window_test swg_client_cui_chat swg_shared_localization swg_shared_network_messages)
endif()

if(TARGET swg_client_hud)
    swg_w821_test(w8_21_status_hud_test swg_client_hud swg_shared_object)
endif()
