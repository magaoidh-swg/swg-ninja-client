# Tests of the chat room screens, the /chatRoom and /ui parsers, the tab editor and the console helper; every test name starts with "w9_09_" (ctest regex w9_09_):
#   w9_09_parsers_unit_test             SwgCuiCommandParserChatRoom, SwgCuiCommandParserUI (+ messagebox / show / chatBubble), CuiConsoleHelper on a real UIText / UITextbox;
#                                       expectations derived by hand (no client install needed)
#   w9_09_screens_unit_test             SwgCuiChatRooms / ...Create / ...Who / ...Ban / ...Invite, SwgCuiChatWindow::TabEditor and SwgCuiChatScreensSetup on pages built from text
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/chat/screens) and add_subdirectory(tests/swgCuiChatScreens).
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W909_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET swg_client_cui_chat_screens_bindings)
    message(FATAL_ERROR "tests/swgCuiChatScreens needs swg_client_cui_chat_screens_bindings (add_subdirectory(src/client/swgUserInterface/chat/screens) first)")
endif()

set(SWG_W909_LIBS swg_client_cui_chat_screens_parser_hook swg_client_cui_chat_screens_bindings swg_client_cui_chat_screens swg_client_cui_chat_rooms swg_client_ui_menu swg_client_ui_data swg_shared_utility swg_shared_file
    swg_shared_config swg_shared_diagnostics)

foreach(t w9_09_parsers_unit_test w9_09_screens_unit_test)
    add_executable(${t} ${t}.cpp)
    target_link_libraries(${t} PRIVATE ${SWG_W909_LIBS})
    target_include_directories(${t} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W909_ROOT}/tests/foundation ${SWG_W909_ROOT}/tests/cuiChatRooms)
    add_test(NAME ${t} COMMAND ${t} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(${t} PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(${t} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endforeach()
