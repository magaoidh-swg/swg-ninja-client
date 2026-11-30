# swg_client_graphics_render -- the draw pipeline above Graphics: ShaderPrimitive, ShaderPrimitiveSorter (+ Phase), Camera.
# Sources live in ../clientGraphics (include root "clientGraphics/..."); this directory only defines the target because it links the shader
# library, which is added after graphics/core.
# Integrate from src/client/CMakeLists.txt after graphics/shader:   add_subdirectory(graphics/core/render)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_graphics_core swg_client_shader swg_shared_object swg_shared_math swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/graphics/core/render needs ${dep}")
    endif()
endforeach()

add_library(swg_client_graphics_render STATIC
    ../clientGraphics/ShaderPrimitive.cpp
    ../clientGraphics/ShaderPrimitiveSorter.cpp
    ../clientGraphics/Camera.cpp)
target_link_libraries(swg_client_graphics_render PUBLIC swg_client_graphics_core swg_client_shader swg_shared_object swg_shared_math swg_shared_foundation_core)
target_compile_features(swg_client_graphics_render PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_graphics_render PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
