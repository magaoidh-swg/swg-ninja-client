# Chat window tests: the chat window's callbacks and receivers, the tab drag / world drop, the popup menu and the tab editor seam, the settings, the
# "commands" parser and the chat colour pane.  Every test name starts with "w18_01_" (ctest -R ^w18_01_).
#   w18_01_chat_window_replay_test     Core3 chat traffic (tells, chat rooms, mail headers) through the real managers and the production window binding into the tabs;
#                                      match making / who / friend / ignore lists, the tab editor's ChangeCompleted
#   w18_01_chat_window_ui_test         the tab drag through UIManager (world drop -> second window, tab back onto the root window), the popup menu, the reset confirmation
#                                      box, the chat actions, the settings round trip
#   w18_01_command_table_parser_test   CuiCommandTableParser: the display group filters, the queued command and its parameters, the jedi state rebuild, the strategy route
#   w18_01_chat_colors_test            SwgCuiOptChatColors: the palette picker, the colour tables in the lists, a picked colour, the word / sentence buttons
# W1801Support.h is also used by tests/w19_04.
get_filename_component(SWG_W1801_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
function(swg_w1801_test name)
    cmake_parse_arguments(T "" "" "SOURCES;LIBS" ${ARGN})
    add_executable(${name} ${name}.cpp ${T_SOURCES})
    target_link_libraries(${name} PRIVATE ${T_LIBS} swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W1801_ROOT}/tests/foundation ${SWG_W1801_ROOT}/tests/chatSystem
        ${SWG_W1801_ROOT}/src/client/cuiGame/hosts)
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(${name} PROPERTIES TIMEOUT 300)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endfunction()

if(TARGET swg_client_cui_chat_screens_bindings)
    swg_w1801_test(w18_01_chat_window_replay_test LIBS swg_client_cui_chat_screens_bindings swg_shared_localization swg_shared_network_messages)
    # WorldDropHost.cpp (cuiGame/hosts) is the production DragOver test of the world; it is compiled in as tests/w16_01 does
    swg_w1801_test(w18_01_chat_window_ui_test SOURCES ${SWG_W1801_ROOT}/src/client/cuiGame/hosts/WorldDropHost.cpp
        LIBS swg_client_cui_chat_screens_bindings swg_client_hud swg_shared_localization swg_shared_network_messages)
endif()

if(TARGET swg_client_cui_game_chat AND TARGET swg_client_game_player AND TARGET swg_client_cui_character)
    swg_w1801_test(w18_01_command_table_parser_test LIBS swg_client_cui_game_chat swg_client_cui_chat swg_client_game_player swg_client_game_object_template
        swg_client_cui_character swg_client_game_command swg_shared_game_data)
endif()

if(TARGET swg_client_cui_options AND TARGET swg_client_toolbar)
    swg_w1801_test(w18_01_chat_colors_test LIBS swg_client_cui_options swg_client_toolbar swg_client_ui_data swg_shared_math)
endif()
