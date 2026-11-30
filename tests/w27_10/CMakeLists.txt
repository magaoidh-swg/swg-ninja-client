# Tests of shuttle boarding.  Select with: ctest -R ^w27_10_
#   w27_10_board_select_wire_test  the ObjectMenuSelectMessage the client sends for the ticket collector's "Board" entry (ITEM_USE 20) against Core3's
#                                  ObjectMenuSelectCallback layout (int64 object, byte radial id); the client has no boardShuttle command of its own

add_executable(w27_10_board_select_wire_test w27_10_board_select_wire_test.cpp)
target_link_libraries(w27_10_board_select_wire_test PRIVATE swg_shared_network_messages swg_client_game_network swg_shared_config swg_loginflow_reference)
target_include_directories(w27_10_board_select_wire_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
if(MSVC)
    target_compile_options(w27_10_board_select_wire_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME w27_10_board_select_wire_test COMMAND w27_10_board_select_wire_test)
set_tests_properties(w27_10_board_select_wire_test PROPERTIES TIMEOUT 120)
