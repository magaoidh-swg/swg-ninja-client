# SOE UdpLibrary tests. Standalone:
#   cmake -S tests/udpParity -B build/udpParity -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/udpParity && ctest --test-dir build/udpParity --output-on-failure
# As part of the top-level build: add_subdirectory(src/shared/network), add_subdirectory(src/shared/network/ping) and
# add_subdirectory(tests/udpParity).
#
# Tests
#   udp_parity_unit_test  behavioural tests of the UdpLibrary pieces (no external files; loopback only)
#   udp_ping_test         PingClient (post-login ping session) against an in-process UDP responder on 127.0.0.1
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_udp_parity_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_UDP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_UDP_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_UDP_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_UDP_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_network)
    add_subdirectory(${SWG_UDP_ROOT}/src/shared/network ${CMAKE_BINARY_DIR}/src_shared_network)
endif()

enable_testing()

foreach(t udp_parity_unit_test udp_ping_test)
    add_executable(${t} ${t}.cpp)
    target_link_libraries(${t} PRIVATE swg_shared_network swg_shared_ping)
    target_include_directories(${t} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    if(MSVC)
        target_compile_options(${t} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME ${t} COMMAND ${t})
    set_tests_properties(${t} PROPERTIES TIMEOUT 300)
endforeach()
