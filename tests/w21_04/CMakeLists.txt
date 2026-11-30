# Tests: engine core remainders (the TCP transport of sharedNetwork, MultiShape / Triangle3d / MultiFractal members, the CrashReportInformation lists,
# the default ObjectTemplate::createObject factory).  One ctest regex selects them all:  ^w21_04_
#   w21_04_unit_test       behaviour worked out independently of the code
#   w21_04_tcp_test        a Service and Connections talking over real TCP on 127.0.0.1 through TcpServer / TcpClient (only 127.0.0.1 is contacted)
#   w21_04_graphics_test   Graphics::drawExtent through the recording graphics plugin
#   w21_04_bindings_test   the production default of the GameNetwork crash report hooks
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_collision swg_shared_terrain swg_shared_crash_report swg_shared_network_connection swg_shared_object_template swg_shared_math swg_client_graphics_core swg_client_game_game_network swg_client_game_object_template)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "tests/w21_04 needs ${dep}")
    endif()
endforeach()

get_filename_component(SWG_W2104_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

add_executable(w21_04_unit_test w21_04_unit_test.cpp)
target_link_libraries(w21_04_unit_test PRIVATE swg_shared_collision swg_shared_terrain swg_shared_crash_report swg_shared_object_template swg_shared_math)
if(MSVC)
    target_compile_options(w21_04_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w21_04_unit_test COMMAND w21_04_unit_test)
set_tests_properties(w21_04_unit_test PROPERTIES TIMEOUT 120)

add_executable(w21_04_tcp_test w21_04_tcp_test.cpp)
target_link_libraries(w21_04_tcp_test PRIVATE swg_shared_network_connection)
target_include_directories(w21_04_tcp_test PRIVATE ${SWG_W2104_ROOT}/tests/networkConnection)   # NetconnTest.h
if(MSVC)
    target_compile_options(w21_04_tcp_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /D_WINSOCK_DEPRECATED_NO_WARNINGS /utf-8)
endif()
add_test(NAME w21_04_tcp_test COMMAND w21_04_tcp_test)
set_tests_properties(w21_04_tcp_test PROPERTIES TIMEOUT 120)

# Graphics::drawExtent through the recording graphics plugin (tests/common/StubGraphicsApi.h)
add_executable(w21_04_graphics_test w21_04_graphics_test.cpp)
target_link_libraries(w21_04_graphics_test PRIVATE swg_client_graphics_core swg_shared_collision swg_shared_math)
target_include_directories(w21_04_graphics_test PRIVATE ${SWG_W2104_ROOT}/tests/common ${SWG_W2104_ROOT}/tests/clientGraphics)
target_compile_definitions(w21_04_graphics_test PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
if(MSVC)
    target_compile_options(w21_04_graphics_test PRIVATE /W4 /utf-8)
endif()
add_test(NAME w21_04_graphics_test COMMAND w21_04_graphics_test)
set_tests_properties(w21_04_graphics_test PROPERTIES TIMEOUT 120)

# the production default of the GameNetwork crash report hooks (CrashReportInformation lists)
add_executable(w21_04_bindings_test w21_04_bindings_test.cpp)
target_link_libraries(w21_04_bindings_test PRIVATE swg_client_game_game_network swg_shared_crash_report swg_client_game_object_template swg_shared_object)
target_compile_definitions(w21_04_bindings_test PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
if(MSVC)
    target_compile_options(w21_04_bindings_test PRIVATE /W4 /utf-8)
endif()
add_test(NAME w21_04_bindings_test COMMAND w21_04_bindings_test)
set_tests_properties(w21_04_bindings_test PROPERTIES TIMEOUT 120)
