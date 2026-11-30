# swg_client_texture_renderer: the clientTextureRenderer core -- TextureRendererTemplate, TextureRenderer,
# TextureRendererList, TextureRendererManager, TextureRendererShaderPrimitive, SetupClientTextureRenderer.
# BlueprintTextureRenderer* and ConfigClientTextureRenderer are in src/client/blueprintTextureRenderer.
# Integrate from src/client/CMakeLists.txt after graphics/core/render (ShaderPrimitive) and graphics/shader:
#     add_subdirectory(textureRenderer)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_shader swg_client_graphics_core swg_client_graphics_render swg_shared_diagnostics swg_shared_file swg_shared_foundation swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/textureRenderer needs ${dep}")
    endif()
endforeach()

if(NOT TARGET swg_client_texture_renderer)
    add_library(swg_client_texture_renderer STATIC
        TextureRendererTemplate.cpp
        TextureRenderer.cpp
        TextureRendererList.cpp
        TextureRendererManager.cpp
        TextureRendererShaderPrimitive.cpp
        SetupClientTextureRenderer.cpp)
    target_include_directories(swg_client_texture_renderer PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_texture_renderer PUBLIC swg_client_shader swg_client_graphics_core swg_client_graphics_render swg_shared_diagnostics swg_shared_file swg_shared_foundation swg_shared_foundation_core)
    target_compile_features(swg_client_texture_renderer PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_texture_renderer PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
