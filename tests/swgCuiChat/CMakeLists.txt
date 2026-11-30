# Chat user interface tests: CuiChatManager, CuiChatParser, CuiSpatialChatManager, CuiChatFormatter, chat window tabs.
#   swg_cui_chat_unit_test   behaviour with hand-derived expectations
get_filename_component(SWG_CHAT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_cui_chat)
    add_executable(swg_cui_chat_unit_test swg_cui_chat_unit_test.cpp)
    target_link_libraries(swg_cui_chat_unit_test PRIVATE swg_client_cui_chat swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(swg_cui_chat_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CHAT_ROOT}/tests/foundation)
    add_test(NAME swg_cui_chat_unit_test COMMAND swg_cui_chat_unit_test)
    set_tests_properties(swg_cui_chat_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(swg_cui_chat_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
