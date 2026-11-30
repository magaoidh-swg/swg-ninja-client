# swg_client_animation -- clientAnimation playback framework (PlaybackScript, PlaybackScriptTemplate(+List), PlaybackAction(+Template) family,
# PlaybackScriptManager, PriorityPlaybackScriptManager, SetupClientAnimation).
#
# Top-level integration (after src/shared/{foundation,random,object,file,config} ...):
#     add_subdirectory(src/client/animation)
#     add_subdirectory(src/client/game/playback)     # the clientGame action templates (needs this library)
#     add_subdirectory(tests/playback)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_foundation swg_shared_foundation_core swg_shared_file swg_shared_config swg_shared_random swg_shared_object)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/animation needs ${dep}: add the src/shared libraries first")
    endif()
endforeach()

add_library(swg_client_animation STATIC
    ConfigClientAnimation.cpp
    PlaybackActionTemplate.cpp
    PlaybackAction.cpp
    PassthroughPlaybackAction.cpp
    WatcherAction.cpp
    WatcherActionTemplate.cpp
    TimerPlaybackAction.cpp
    TimerPlaybackActionTemplate.cpp
    StopActionTemplate.cpp
    PlaybackScriptTemplate.cpp
    PlaybackScriptTemplateList.cpp
    PlaybackScript.cpp
    PlaybackScriptManager.cpp
    PriorityPlaybackScriptManager.cpp
    SetupClientAnimation.cpp)
target_include_directories(swg_client_animation PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_animation PUBLIC
    swg_shared_object swg_shared_foundation_core swg_shared_file swg_shared_config swg_shared_random)
target_compile_features(swg_client_animation PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_animation PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
