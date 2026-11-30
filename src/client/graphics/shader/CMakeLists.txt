# clientGraphics shader system: ShaderTemplateList, StaticShaderTemplate / StaticShader, Shader, Material,
# ShaderEffect(List), ShaderImplementation(List) with its passes / stages / programs, SwitchShader / SwitchTextureShader, GraphicsOptionTags and
# the sharedSwitcher state generators they use.  GraphicsOptionTags is client-graphics-core's (consolidated at integration).
#
# Integrate from src/client/CMakeLists.txt after graphics/core:
#     add_subdirectory(graphics/shader)
# NOTE: the Assets/Rendering loader library src/client/appearance (swg_client_appearance) defines global structs with the same names as the classes here
# (ShaderTemplate, ShaderEffect, ShaderImplementation*, ShaderMaterial is distinct).  Do not link both into one binary until the appearance
# loader types are moved into a namespace.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_foundation swg_shared_foundation_core swg_shared_file swg_shared_debug swg_shared_math swg_shared_random swg_client_graphics_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/graphics/shader needs ${dep}: add_subdirectory(src/shared), src/shared/foundation, src/shared/random and src/shared/math first")
    endif()
endforeach()

if(NOT TARGET swg_client_shader)
    add_library(swg_client_shader STATIC
        ShaderHost.cpp
        ShaderHostGl.cpp
        Material.cpp
        Shader.cpp
        ShaderImplementation.cpp
        ShaderImplementationList.cpp
        ShaderEffect.cpp
        ShaderEffectList.cpp
        ShaderTemplateList.cpp
        StaticShaderTemplate.cpp
        StaticShader.cpp
        Switcher.cpp
        SwitchShader.cpp
        SwitchTextureShader.cpp)
    target_include_directories(swg_client_shader PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    # GraphicsApi.h (the recovered Gl_api ABI) is only needed by ShaderHostGl.cpp
    target_include_directories(swg_client_shader PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../ClientGraphics)
    # swg_client_graphics_core: GraphicsOptionTags (the shader package's own copy was consolidated onto it at integration), Graphics, TextureList
    target_link_libraries(swg_client_shader PUBLIC swg_client_graphics_core swg_shared_math swg_shared_random swg_shared_file swg_shared_foundation_core swg_shared_foundation swg_shared_debug)
    target_compile_features(swg_client_shader PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_shader PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
