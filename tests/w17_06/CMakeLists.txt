# Tests of the travel, structure and entertainer flows.  One ctest regex selects them all:  ^w17_06_
#   w17_06_core3_flow_test        the travel, dance / music and social messages exactly as Core3 writes them (EnterTicketPurchaseModeMessage, PlanetTravelPointListResponse /
#                                 Request, CreatureObjectDeltaMessage6 performance type / mood, Flourish 0x166, Emote 0x12E) through the client, and the production
#                                 overlay host's turn towards the target of a social (no client install needed)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_screen_hosts swg_client_game_performance swg_client_game_object swg_client_game_object_template swg_client_particle_runtime swg_client_particle_template)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "tests/w17_06 needs ${dep}")
    endif()
endforeach()

get_filename_component(SWG_W1706_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

add_executable(w17_06_core3_flow_test w17_06_core3_flow_test.cpp)
target_link_libraries(w17_06_core3_flow_test PRIVATE swg_client_screen_hosts swg_client_game_performance swg_client_game_object swg_client_game_object_template
                      swg_client_particle_runtime swg_client_particle_template swg_client_game_command swg_shared_network_messages_world swg_shared_network_messages)
target_include_directories(w17_06_core3_flow_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W1706_ROOT}/tests/performance ${SWG_W1706_ROOT}/tests/foundation)
target_compile_definitions(w17_06_core3_flow_test PRIVATE NOMINMAX)
if(MSVC)
    target_compile_options(w17_06_core3_flow_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w17_06_core3_flow_test COMMAND w17_06_core3_flow_test)
set_tests_properties(w17_06_core3_flow_test PROPERTIES TIMEOUT 180)
