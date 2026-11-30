# swg_client_render_world -- RenderWorld over dpvs.dll: cells, portals, lights, drawScene into ShaderPrimitiveSorter.
# Classes: RenderWorld with RenderWorldNamespace::PortalAppearance, Light, RenderWorld::CellNotification / OcclusionNotification and
# RenderWorldCommander.
# RenderWorldServices is part of ../dpvs (DpvsBridge).
# RenderWorldCamera lives in src/client/game/camera (swg_client_game_camera); its drawScene reaches RenderWorld through
# CameraExternals::hooks() renderWorldHideObject / renderWorldDrawScene, bound to RenderWorld::hideObjectAndChildren / drawScene by the owner of both.
# Integrate from src/client/CMakeLists.txt after graphics/core/render:   add_subdirectory(graphics/renderWorld)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_dpvs swg_client_graphics_render swg_client_graphics_core swg_shared_object swg_shared_math swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/graphics/renderWorld needs ${dep}")
    endif()
endforeach()

add_library(swg_client_render_world STATIC
    RenderWorld.cpp
    RenderWorldCommander.cpp
    Light.cpp)
target_include_directories(swg_client_render_world PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_render_world PUBLIC swg_client_dpvs swg_client_graphics_render swg_client_graphics_core swg_shared_object swg_shared_math swg_shared_foundation_core)
target_compile_features(swg_client_render_world PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_render_world PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
