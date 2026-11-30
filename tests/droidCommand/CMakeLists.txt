# Droid command screen tests; every test name starts with "w16_02_" (ctest -R ^w16_02_):
#   w16_02_droid_unit_test    the helper unit, the string constants and SwgCuiDroidCommand on a synthetic "/PDA.droidcommand" page (the real UIList / UIButton / UIText widgets), a scripted
#                             SwgCuiDroidCommandHost and in-memory string tables; hand-derived expectations (no client install needed)
#   w16_02_droid_host_test    the production host: the binding in ClientScreenHosts and the controller message over GameNetwork (a recording connection)
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/misc/droidCommand) and add_subdirectory(droidCommand) in tests/CMakeLists.txt.
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W1602_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET swg_client_cui_droid_command)
    message(FATAL_ERROR "tests/droidCommand needs swg_client_cui_droid_command (add_subdirectory(src/client/swgUserInterface/misc/droidCommand) first)")
endif()

set(SWG_W1602_LIBS swg_client_cui_droid_command swg_client_game_object swg_client_game_object_template swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)

function(swg_w1602_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE ${SWG_W1602_LIBS})
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W1602_ROOT}/tests/foundation)
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(${name} PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endfunction()

swg_w1602_test(w16_02_droid_unit_test)

# the production host (src/client/cuiGame/hosts/DroidCommandScreenHost.cpp): the binding in ClientScreenHosts and the controller message over GameNetwork (a recording connection)
if(TARGET swg_client_screen_hosts AND TARGET swg_client_game_game_network)
    add_executable(w16_02_droid_host_test w16_02_droid_host_test.cpp)
    target_link_libraries(w16_02_droid_host_test PRIVATE swg_client_screen_hosts swg_client_cui_droid_command swg_client_game_game_network swg_shared_network_connection swg_shared_network_messages
                                                         swg_shared_network swg_client_game_object swg_client_game_object_template swg_shared_utility swg_shared_file swg_shared_config
                                                         swg_shared_diagnostics ws2_32)
    target_include_directories(w16_02_droid_host_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W1602_ROOT}/tests/foundation ${SWG_W1602_ROOT}/tests/common ${SWG_W1602_ROOT}/tests/clientGraphics)
    target_compile_definitions(w16_02_droid_host_test PRIVATE NOMINMAX)
    add_test(NAME w16_02_droid_host_test COMMAND w16_02_droid_host_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w16_02_droid_host_test PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(w16_02_droid_host_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /D_WINSOCK_DEPRECATED_NO_WARNINGS /utf-8)
    endif()
endif()
