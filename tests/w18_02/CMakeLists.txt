# Tests (the client command functions and the NPC conversation).  Every test name starts with "w18_02_"
# (ctest -R ^w18_02_).  Part of the test build: tests/CMakeLists.txt add_subdirectory.
#   w18_02_handlers_test        the 48 command functions of CommandHandlers (open, examine, pickup, equip, drop, activate, conversation, map locations, friends, language, the CSR
#                               commands ...) run through the real ClientCommandQueue the way the radial menu / command line runs them; the binding table
#   w18_02_conversation_test    the NPC conversation end to end: the bytes Core3 writes (StartNpcConversation, NpcConversationMessage, StringList, StopNpcConversation) through
#                               the controller dispatch into CuiConversationManager and the conversation menu, the commands the client answers with as Core3 parses them
#   w18_02_group_test  the group invitation (GroupInviteManager) with Core3's CREO6 delta, /join and /decline, and the bank slot of the
#                               managers host
#   w18_02_routing_test         ClientOpenContainerMessage, SceneDestroyObject and SuiCreatePageMessage in Core3's layouts reach their receivers
# W1802Support.h and W1802World.h are also used by tests/w19_04.
get_filename_component(SWG_W18_02_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_screen_hosts)
    message(STATUS "tests/w18_02: swg_client_screen_hosts not configured -- skipped")
    return()
endif()

set(SWG_W18_02_LIBS swg_client_screen_hosts swg_client_game_player swg_client_game_command swg_client_game_object swg_client_game_object_template swg_client_game_ship
    swg_client_cui_managers swg_client_cui_settings swg_client_cui_combat swg_client_cui_chat swg_client_cui_community swg_client_swgcui_core
    swg_shared_network_messages swg_shared_network_messages_commerce swg_shared_game_data swg_shared_game_packaging swg_shared_localization swg_shared_utility swg_shared_file
    swg_shared_config swg_shared_diagnostics swg_shared_object swg_shared_container swg_shared_foundation)
set(SWG_W18_02_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W18_02_ROOT}/tests/w17_03 ${SWG_W18_02_ROOT}/tests/foundation ${SWG_W18_02_ROOT}/tests/common)

function(swg_w18_02_test name)
    add_executable(${name} ${name}.cpp ${ARGN})
    target_link_libraries(${name} PRIVATE ${SWG_W18_02_LIBS})
    target_include_directories(${name} PRIVATE ${SWG_W18_02_INCLUDES})
    target_compile_definitions(${name} PRIVATE NOMINMAX)
    target_compile_features(${name} PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /wd4458 /wd4121 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endfunction()

swg_w18_02_test(w18_02_handlers_test)
add_test(NAME w18_02_handlers_test COMMAND w18_02_handlers_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w18_02_handlers_test PROPERTIES TIMEOUT 180)

swg_w18_02_test(w18_02_conversation_test)
target_link_libraries(w18_02_conversation_test PRIVATE swg_client_player_message_bindings)
add_test(NAME w18_02_conversation_test COMMAND w18_02_conversation_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w18_02_conversation_test PROPERTIES TIMEOUT 180)

# the tests that run the application's own hosts: the libraries of the client executable and ClientGameHosts.cpp (the production ManagersHost) compiled in
if(TARGET SwgClient)
    foreach(t w18_02_group_test w18_02_routing_test)
        swg_w18_02_test(${t} ${SWG_W18_02_ROOT}/src/game/client/application/SwgClient/ClientGameHosts.cpp)
        target_include_directories(${t} PRIVATE ${SWG_W18_02_ROOT}/src/game/client/application/SwgClient)
        target_link_libraries(${t} PRIVATE $<TARGET_PROPERTY:SwgClient,LINK_LIBRARIES>)
        target_link_options(${t} PRIVATE /DEBUG)   # a pdb in Release: CrashTrace names the function of an access violation
        add_test(NAME ${t} COMMAND ${t} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
        set_tests_properties(${t} PROPERTIES TIMEOUT 300)
    endforeach()
endif()
