# The in-world object stream consumer GroundSceneMessages (GroundScene::receiveMessage) retargeted onto the real clientGame objects in the real World.
# the empirical LoginFlow / GameSession (the login and world session over a bare UdpManager) are retired from the product; the client transport is GameNetwork
# (src/client/game/gameNetwork) and the stream reaches this library through GameMessageRouter.  LoginFlow lives on as test support only (tests/network/loginflow).
# Needs swg_shared_network_messages (src/shared/network), swg_shared_config (src/shared) and, for the real objects, swg_client_game_world
# (src/client/game/world: ClientWorld and the object classes).
cmake_minimum_required(VERSION 3.16)
add_library(swg_client_game_network STATIC GroundSceneMessages.cpp GroundSceneRealObjects.cpp)
target_include_directories(swg_client_game_network PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_network PUBLIC swg_shared_network_messages swg_shared_config swg_client_game_world swg_shared_object_template ws2_32)
target_compile_features(swg_client_game_network PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_network PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
