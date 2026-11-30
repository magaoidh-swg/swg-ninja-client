# Tests of the shared AbstractFile and the chat parser hooks; every test name starts with "w10i_01_" (ctest regex w10i_01_)
#   w10i_01_abstractfile_test   the one AbstractFile (StdioFile + the localization file under LocalizedStringTable), StdioFile behaviour, and the chat parser hooks
#                               (sub parsers, gameOptionChanged -> SwgCuiOptExternals, a scripted "help" line)
# As part of the top-level build: add_subdirectory(tests/abstractFile) (after src/client/swgUserInterface/chat/screens).
get_filename_component(SWG_W10I01_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(TARGET swg_client_cui_chat_screens_parser_hook)
    add_executable(w10i_01_abstractfile_test w10i_01_abstractfile_test.cpp)
    target_link_libraries(w10i_01_abstractfile_test PRIVATE swg_client_cui_chat_screens_parser_hook swg_client_cui_chat_screens swg_client_cui_chat swg_shared_localization
        swg_shared_abstract_file swg_client_ui_menu swg_client_ui_data swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w10i_01_abstractfile_test PRIVATE ${SWG_W10I01_ROOT}/tests/foundation)
    add_test(NAME w10i_01_abstractfile_test COMMAND w10i_01_abstractfile_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w10i_01_abstractfile_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w10i_01_abstractfile_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
