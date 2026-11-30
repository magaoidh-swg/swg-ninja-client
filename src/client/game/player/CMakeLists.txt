# swg_client_game_player -- player control: PlayerCreatureController (input messages -> movement, DataTransform cadence, client commands to the server),
# its seams (PlayerControlExternals), the controller wire bridge, the camera binding and the audio adapter.
# Top-level integration (after src/client/game/camera, src/client/game/command, src/client/game/object, src/client/audio):
#     add_subdirectory(src/client/game/player)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_object swg_client_game_world swg_client_game_camera swg_client_game_command swg_client_audio swg_shared_object swg_shared_network_messages
            swg_shared_utility_services swg_shared_game_data)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/player needs ${dep}")
    endif()
endforeach()

add_library(swg_client_game_player STATIC
    PlayerControlExternals.cpp
    PlayerCreatureController.cpp
    PlayerCreatureControllerMessages.cpp
    PlayerMessageExternals.cpp
    PlayerCommandQueueHost.cpp
    ControllerWireBridge.cpp
    CameraPlayerBinding.cpp
    GroundSceneInput.cpp
    ../command/CommandCppFuncs.cpp
    ../audio/ObjectAudioAdapter.cpp)
target_include_directories(swg_client_game_player PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../command ${CMAKE_CURRENT_SOURCE_DIR}/../audio)
target_link_libraries(swg_client_game_player PUBLIC swg_client_game_object swg_client_game_world swg_client_game_camera swg_client_game_command swg_client_audio
    swg_shared_object swg_shared_network_messages swg_shared_utility_services swg_shared_game_data swg_shared_inputMap swg_shared_ioWin swg_shared_unicode)
target_compile_features(swg_client_game_player PUBLIC cxx_std_17)
if(MSVC)
    # /wd4458: the callback-owner parameter name of src/shared/autoDelta/AutoDelta{Map,Set,Vector}.h (not owned by this package) hides a member
    target_compile_options(swg_client_game_player PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
