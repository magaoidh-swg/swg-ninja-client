# sharedNetwork connection-layer tests (Connection / NetworkHandler / Service / Address / Sock / UdpLibraryMT / ManagerHandler).
# Standalone:  cmake -S tests/networkConnection -B build/netconn -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#              cmake --build build/netconn --target netconn_unit_test netconn_loopback_test
#              ctest --test-dir build/netconn --output-on-failure
# As part of the top-level build: add_subdirectory(src/shared/network/connection), add_subdirectory(tests/networkConnection).
# Never contacts anything but 127.0.0.1.
#
# netconn_unit_test      behaviour of every class (config table, setup data, Address, Sock errors, UdpSock,
#                        ManagerHandler compression bookkeeping, NetworkHandler statistics / dispatch throttle, Connection statistics / TCP framing,
#                        Events, LogicalPacket)
# netconn_loopback_test  a Service and Connections talking over real UDP on 127.0.0.1 through the repository's UdpLibrary, with and without the
#                        network thread: deferred sends, ordering, broadcast, overflow, disconnect, compression
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_netconn_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_NCT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_network_connection)
    add_subdirectory(${SWG_NCT_ROOT}/src/shared/network/connection ${CMAKE_BINARY_DIR}/src_shared_network_connection)
endif()
if(NOT TARGET swg_shared_network_messages)
    add_subdirectory(${SWG_NCT_ROOT}/src/shared/network ${CMAKE_BINARY_DIR}/src_shared_network)
endif()

enable_testing()

foreach(t netconn_unit_test netconn_loopback_test)
    add_executable(${t} ${t}.cpp)
    target_link_libraries(${t} PRIVATE swg_shared_network_connection)
    target_include_directories(${t} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    if(MSVC)
        target_compile_options(${t} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /D_WINSOCK_DEPRECATED_NO_WARNINGS /utf-8)
    endif()
endforeach()
add_test(NAME netconn_unit_test COMMAND netconn_unit_test)
set_tests_properties(netconn_unit_test PROPERTIES TIMEOUT 300)
add_test(NAME netconn_loopback_test COMMAND netconn_loopback_test)
set_tests_properties(netconn_loopback_test PROPERTIES TIMEOUT 300)
