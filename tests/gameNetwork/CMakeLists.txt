# GameNetwork hub and client connection class tests.
# Standalone:  cmake -S tests/gameNetwork -B build/gameNetwork -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
# As part of the top-level build: add_subdirectory(src/client/game/gameNetwork) and add_subdirectory(tests/gameNetwork).  Never contacts anything but 127.0.0.1.
#
# game_network_unit_test      the listener, state, scene start, controller routing, sync stamp helpers (no sockets)
# game_network_loopback_test  ConnectionServerConnection / LoginConnection against a Service on 127.0.0.1 through the real connection layer
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_game_game_network)
    message(FATAL_ERROR "tests/gameNetwork needs swg_client_game_game_network (add_subdirectory(src/client/game/gameNetwork) first)")
endif()

get_filename_component(SWG_GN_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

add_executable(game_network_unit_test game_network_unit_test.cpp)
target_link_libraries(game_network_unit_test PRIVATE swg_client_game_game_network swg_client_game_object_template)
target_include_directories(game_network_unit_test PRIVATE ${SWG_GN_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(game_network_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME game_network_unit_test COMMAND game_network_unit_test)
set_tests_properties(game_network_unit_test PROPERTIES TIMEOUT 120)

add_executable(game_network_loopback_test game_network_loopback_test.cpp)
target_link_libraries(game_network_loopback_test PRIVATE swg_client_game_game_network swg_shared_network_connection ws2_32)
target_include_directories(game_network_loopback_test PRIVATE ${SWG_GN_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(game_network_loopback_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /D_WINSOCK_DEPRECATED_NO_WARNINGS /utf-8)
endif()
add_test(NAME game_network_loopback_test COMMAND game_network_loopback_test)
set_tests_properties(game_network_loopback_test PROPERTIES TIMEOUT 300)
