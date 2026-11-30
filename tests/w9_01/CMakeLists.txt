# tests: GameNetwork is the only client transport.  One ctest regex selects them all:  ^w9_01_
#   w9_01_router_test           GameMessageRouter (MessageDispatch route of the object stream) and the envelope as a Message<ByteStream>
#   w9_01_transport_test        LoginConnection / ConnectionServerConnection / TaskConnection over real UDP on 127.0.0.1 against three Services: LoginClientId, ClientIdMsg with the
#                               issued token, the login phase messages as Message<ByteStream> payloads (CuiLoginManager's way), CmdStartScene -> the scene start hook,
#                               the object stream through the router, GameNetwork::send / setSceneChannel, the task command
#   w9_01_controller_data_test  ObjControllerMessage payload -> MessageQueue::Data (ControllerWireBridge::makeQueueData) and the delivery to an object's controller
#   w9_01_ground_receiver_test  the GroundScene receiver branches: ServerTimeMessage time of day, pvp status, music override, container open, logout
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_game_network swg_client_game_network swg_client_game_player swg_client_game_core swg_shared_network_connection)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "tests/w9_01 needs ${dep}")
    endif()
endforeach()

get_filename_component(SWG_W901_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

set(SWG_W901_COMPILE_OPTIONS /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /D_WINSOCK_DEPRECATED_NO_WARNINGS /utf-8)

function(swg_w901_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE ${ARGN})
    target_include_directories(${name} PRIVATE ${SWG_W901_ROOT}/tests/foundation)
    if(MSVC)
        target_compile_options(${name} PRIVATE ${SWG_W901_COMPILE_OPTIONS})
    endif()
endfunction()

swg_w901_test(w9_01_router_test swg_client_game_game_network swg_client_game_network swg_shared_network_messages)
add_test(NAME w9_01_router_test COMMAND w9_01_router_test)
set_tests_properties(w9_01_router_test PROPERTIES TIMEOUT 120)

swg_w901_test(w9_01_transport_test swg_client_game_game_network swg_shared_network_connection ws2_32)
add_test(NAME w9_01_transport_test COMMAND w9_01_transport_test)
set_tests_properties(w9_01_transport_test PROPERTIES TIMEOUT 300)

swg_w901_test(w9_01_controller_data_test swg_client_game_player swg_client_game_game_network swg_client_game_object_template)
add_test(NAME w9_01_controller_data_test COMMAND w9_01_controller_data_test)
set_tests_properties(w9_01_controller_data_test PROPERTIES TIMEOUT 120)

swg_w901_test(w9_01_ground_receiver_test swg_client_game_core swg_client_game_object_template)
add_test(NAME w9_01_ground_receiver_test COMMAND w9_01_ground_receiver_test)
set_tests_properties(w9_01_ground_receiver_test PROPERTIES TIMEOUT 120)
