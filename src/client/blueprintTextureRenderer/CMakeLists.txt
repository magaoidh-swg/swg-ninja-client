# swg_client_blueprint_texture_renderer -- the .trt blueprint texture renderers:
# BlueprintTextureRendererTemplate ('BTRT', with its camera setups, render commands, prepare conditions / operations and variable factories),
# BlueprintSharedTextureRenderer, BlueprintTextureRenderer, BlueprintTextureRendererCamera and ConfigClientTextureRenderer.
# Integrate from src/client/CMakeLists.txt after textureRenderer:
#     add_subdirectory(blueprintTextureRenderer)
# Binding: SetupClientTextureRenderer needs the two hooks registered before install() (bindBlueprintTextureRenderer() in BlueprintTextureRendererSetup.h).
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_texture_renderer swg_client_shader swg_client_graphics_core swg_client_graphics_render swg_shared_customization_data swg_shared_math
            swg_shared_config swg_shared_file swg_shared_foundation swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/blueprintTextureRenderer needs ${dep}")
    endif()
endforeach()

if(NOT TARGET swg_client_blueprint_texture_renderer)
    add_library(swg_client_blueprint_texture_renderer STATIC
        ConfigClientTextureRenderer.cpp
        BlueprintTextureRendererTemplate.cpp
        BlueprintSharedTextureRenderer.cpp
        BlueprintTextureRenderer.cpp
        BlueprintTextureRendererSetup.cpp)
    target_include_directories(swg_client_blueprint_texture_renderer PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_blueprint_texture_renderer PUBLIC swg_client_texture_renderer swg_client_shader swg_client_graphics_core swg_client_graphics_render
        swg_shared_customization_data swg_shared_math swg_shared_config swg_shared_file swg_shared_foundation swg_shared_foundation_core)
    target_compile_features(swg_client_blueprint_texture_renderer PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_blueprint_texture_renderer PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
