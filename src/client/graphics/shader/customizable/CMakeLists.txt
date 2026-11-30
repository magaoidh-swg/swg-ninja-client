# swg_client_customizable_shader: CustomizableShaderTemplate ('CSHD') and CustomizableShader.
# Integrate from src/client/CMakeLists.txt after graphics/shader (the shared customizationData / math libraries are configured before src/client):
#     add_subdirectory(graphics/shader/customizable)
# Binding: CustomizableShaderTemplate::install() registers the 'CSHD' creation function; it replaces core/CustomizableShaderStandIn::install() in
# SetupClientGame.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_shader swg_client_graphics_core swg_shared_customization_data swg_shared_math swg_shared_foundation swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/graphics/shader/customizable needs ${dep}")
    endif()
endforeach()

if(NOT TARGET swg_client_customizable_shader)
    add_library(swg_client_customizable_shader STATIC
        CustomizableShaderTemplate.cpp
        CustomizableShader.cpp)
    target_include_directories(swg_client_customizable_shader PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_customizable_shader PUBLIC swg_client_shader swg_client_graphics_core swg_shared_customization_data swg_shared_math swg_shared_foundation swg_shared_foundation_core)
    target_compile_features(swg_client_customizable_shader PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_customizable_shader PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
