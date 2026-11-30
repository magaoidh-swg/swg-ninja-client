# swg_client_game_game_network -- the clientGame network hub: GameNetwork (connection state, login token, scene start, controller message routing, send), the
# client GameNetworkConnection / ConnectionServerConnection / LoginConnection and the GameNetworkExternals seams.
# Needs (all added by the top-level CMakeLists): swg_shared_network_connection, swg_shared_network_messages, swg_shared_message_dispatch, swg_shared_object,
# swg_shared_config, swg_shared_diagnostics, swg_shared_foundation_core, swg_client_game_object, swg_client_game_commerce (GameMessageEnvelope.h), swg_shared_log (the
# "Network" lag report).
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_network_connection swg_shared_network_messages swg_shared_message_dispatch swg_shared_object swg_shared_config swg_shared_diagnostics
            swg_shared_foundation_core swg_client_game_object swg_client_game_commerce swg_shared_log)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/gameNetwork needs ${dep}: add the src/shared subdirectories, src/client and src/client/game/commerce first")
    endif()
endforeach()

add_library(swg_client_game_game_network STATIC
    GameNetworkExternals.cpp
    ClientGameNetworkConnection.cpp
    ConnectionServerConnection.cpp
    LoginConnection.cpp
    TaskConnection.cpp
    GameMessageRouter.cpp
    GameMessageAudit.cpp
    PendingReceivers.cpp
    GameNetworkWireLog.cpp   # test infrastructure: the outgoing message stream of an offline run (x86 / x64 wire parity)
    GameNetwork.cpp)
target_include_directories(swg_client_game_game_network PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_game_network PUBLIC
    swg_shared_network_connection swg_shared_network_messages swg_shared_message_dispatch swg_shared_object swg_shared_config swg_shared_diagnostics
    swg_shared_foundation_core swg_client_game_object swg_client_game_commerce swg_shared_log swg_shared_crash_report)
target_compile_features(swg_client_game_game_network PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_game_network PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
