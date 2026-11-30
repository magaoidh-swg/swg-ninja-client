# tests: the controller message dispatch and the creature movement.  One ctest regex selects them all:  ^w9_02_
#   w9_02_dispatch_test  PlayerCreatureController::handleMessage: the number of cases, every case with hand derived arguments, the controller wire bridge payloads
#   w9_02_controller_test CreatureController::handleMessage / RemoteCreatureController, PlayerObject::setBiography and the equip arrangement search
#   w9_02_bindings_test  PlayerMessageBindings: the dispatched server messages reach the managers of the user interface layer
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_player swg_client_game_object swg_client_game_object_template swg_client_game_command)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "tests/w9_02 needs ${dep}")
    endif()
endforeach()

get_filename_component(SWG_W902_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

set(SWG_W902_COMPILE_OPTIONS /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)

function(swg_w902_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE ${ARGN})
    target_include_directories(${name} PRIVATE ${SWG_W902_ROOT}/tests/foundation)
    if(MSVC)
        target_compile_options(${name} PRIVATE ${SWG_W902_COMPILE_OPTIONS})
    endif()
endfunction()

swg_w902_test(w9_02_dispatch_test swg_client_game_player swg_client_game_object swg_client_game_object_template swg_client_game_command)
add_test(NAME w9_02_dispatch_test COMMAND w9_02_dispatch_test)
set_tests_properties(w9_02_dispatch_test PROPERTIES TIMEOUT 120)

swg_w902_test(w9_02_controller_test swg_client_game_player swg_client_game_object swg_client_game_object_template swg_client_game_command swg_client_cui_managers)
add_test(NAME w9_02_controller_test COMMAND w9_02_controller_test)
set_tests_properties(w9_02_controller_test PROPERTIES TIMEOUT 120)

if(TARGET swg_client_player_message_bindings)
    swg_w902_test(w9_02_bindings_test swg_client_player_message_bindings swg_client_game_object_template)
    add_test(NAME w9_02_bindings_test COMMAND w9_02_bindings_test)
    set_tests_properties(w9_02_bindings_test PROPERTIES TIMEOUT 120)
endif()
