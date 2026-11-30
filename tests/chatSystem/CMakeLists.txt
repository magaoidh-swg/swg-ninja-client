# Instant message and chat listener tests.
#   w9_06_unit_test    tells, replies, the answers of the chat server, the AFK auto response, the command functions and the chat room manager listener on synthetic messages
#                      (known answers), the generated StringIds / sound names
cmake_minimum_required(VERSION 3.16)

add_executable(w9_06_unit_test chatsystem_unit_test.cpp unit_rooms.cpp)
target_link_libraries(w9_06_unit_test PRIVATE swg_client_cui_game_chat)
target_include_directories(w9_06_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(w9_06_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
add_test(NAME w9_06_unit_test COMMAND w9_06_unit_test)
set_tests_properties(w9_06_unit_test PROPERTIES TIMEOUT 120)
