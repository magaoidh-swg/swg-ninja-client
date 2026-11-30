# swg_client_game_camera -- clientGame cameras: RenderWorldCamera, GameCamera, FreeCamera, FreeChaseCamera, the camera
# subset of ConfigClientGame and the InputScheme ground input map fetch.
# Integrate from src/client/CMakeLists.txt (after graphics/core/render and the shared libraries):   add_subdirectory(game/camera)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_graphics_core swg_client_graphics_render swg_client_shader swg_shared_object swg_shared_math swg_shared_foundation_core
        swg_shared_random swg_shared_inputMap swg_shared_ioWin swg_shared_config swg_shared_utility_services swg_shared_localization swg_shared_unicode)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/camera needs ${dep}")
    endif()
endforeach()

add_library(swg_client_game_camera STATIC
    CameraExternals.cpp
    ConfigClientGame.cpp
    RenderWorldCamera.cpp
    GameCamera.cpp
    FreeCamera.cpp
    FreeChaseCamera.cpp
    DebugPortalCamera.cpp
    InputScheme.cpp)
target_include_directories(swg_client_game_camera PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_camera PUBLIC swg_client_graphics_render swg_client_graphics_core swg_client_shader swg_shared_object
    swg_shared_math swg_shared_random swg_shared_inputMap swg_shared_ioWin swg_shared_foundation_core swg_shared_config swg_shared_utility_services
    swg_shared_localization swg_shared_unicode
    # DebugPortalCamera (camera 5): the dead reckoning model of its path playback and the Iff reader of loadPath
    swg_client_game_dynamics swg_shared_file)
target_compile_features(swg_client_game_camera PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_camera PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
