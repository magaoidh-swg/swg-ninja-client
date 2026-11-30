# Ground input, movement and the chat window's Enter key.  Select every test with: ctest -R w10j_01_
#   w10j_01_chat_input_test       the chat window's command line as the live chain drives it: Enter on the page sends and releases the keyboard, the 23 chat actions, startChat text,
#                                 the root window's command parser receiver (no assets)
get_filename_component(SWG_W10J01_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_cui_chat)
    add_executable(w10j_01_chat_input_test w10j_01_chat_input_test.cpp)
    target_link_libraries(w10j_01_chat_input_test PRIVATE swg_client_cui_chat swg_shared_localization swg_shared_network_messages swg_shared_utility swg_shared_file swg_shared_config
        swg_shared_diagnostics)
    target_include_directories(w10j_01_chat_input_test PRIVATE ${SWG_W10J01_ROOT}/tests/hudGroundChat ${SWG_W10J01_ROOT}/tests/groundHud ${SWG_W10J01_ROOT}/tests/foundation)
    add_test(NAME w10j_01_chat_input_test COMMAND w10j_01_chat_input_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    target_link_options(w10j_01_chat_input_test PRIVATE /DEBUG)
    set_tests_properties(w10j_01_chat_input_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w10j_01_chat_input_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
