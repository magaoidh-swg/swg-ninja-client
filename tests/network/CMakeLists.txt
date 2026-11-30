# Network tests. Standalone:  cmake -S tests/network -B build/network -G Ninja -DCMAKE_BUILD_TYPE=Release
#   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1), then  cmake --build build/network && ctest --test-dir build/network
# As part of the top-level build: add_subdirectory(src/shared/network) and add_subdirectory(tests/network).
# Never contacts anything but 127.0.0.1.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_network_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_NET_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_NET_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_network)
    add_subdirectory(${SWG_NET_ROOT}/src/shared/network ${CMAKE_BINARY_DIR}/src_shared_network)
endif()

if(NOT TARGET swg_client_game_network)
    add_subdirectory(${SWG_NET_ROOT}/src/client/game/network ${CMAKE_BINARY_DIR}/src_client_game_network)
endif()

# LoginFlow / GameSession (a login and world session state machine over a bare UdpManager) are not part of the client: GameNetwork is the transport.  They stay
# here as test support: the login tests drive the state machine with synthetic messages.
add_library(swg_loginflow_reference STATIC loginflow/LoginFlow.cpp loginflow/GameSession.cpp)
target_include_directories(swg_loginflow_reference PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/loginflow)
target_link_libraries(swg_loginflow_reference PUBLIC swg_client_game_network swg_shared_network_messages swg_shared_config ws2_32)
target_compile_features(swg_loginflow_reference PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_loginflow_reference PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

foreach(t network_unit_test network_login_test network_game_unit_test)
    add_executable(${t} ${t}.cpp)
    target_link_libraries(${t} PRIVATE swg_shared_network_messages swg_client_game_network swg_shared_config swg_loginflow_reference)
    target_include_directories(${t} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    if(MSVC)
        target_compile_options(${t} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
    endif()
endforeach()

enable_testing()
add_test(NAME network_unit_test COMMAND network_unit_test)
set_tests_properties(network_unit_test PROPERTIES TIMEOUT 300)
add_test(NAME network_game_unit_test COMMAND network_game_unit_test)
set_tests_properties(network_game_unit_test PROPERTIES TIMEOUT 120)
add_test(NAME network_login_test COMMAND network_login_test)
set_tests_properties(network_login_test PROPERTIES TIMEOUT 120)
