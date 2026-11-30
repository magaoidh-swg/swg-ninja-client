# swg_client_sky -- the drawable half of the sky: SkyBoxAppearance, StarAppearance, GradientSkyAppearance,
# CloudLayerAppearance, CelestialAppearance, PlanetAppearance and SkyBox6SidedAppearance with their LocalShaderPrimitives, plus SkyHooks which wires them into the
# seams of src/client/environment (GroundEnvironmentExternals / EnvironmentExternals).
#
# Integrate from the top level CMakeLists.txt after src/client/environment:
#     add_subdirectory(src/client/environment/sky)
#     add_subdirectory(tests/skyRender)               (in tests/CMakeLists.txt)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_environment swg_client_object swg_client_render_world swg_client_graphics_render swg_client_graphics_core swg_client_shader swg_shared_object swg_shared_math
            swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/environment/sky needs ${dep}")
    endif()
endforeach()

add_library(swg_client_sky STATIC
    SkyBoxAppearance.cpp
    StarAppearance.cpp
    WeatherManager.cpp
    GradientSkyAppearance.cpp
    CloudLayerAppearance.cpp
    CelestialAppearance.cpp
    PlanetAppearance.cpp
    SkyBox6SidedAppearance.cpp
    SkyHooks.cpp)
target_include_directories(swg_client_sky PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../../graphics/core/clientGraphics)
target_link_libraries(swg_client_sky PUBLIC
    swg_client_environment swg_client_object swg_client_render_world swg_client_graphics_render swg_client_graphics_core swg_client_shader
    swg_shared_object swg_shared_math swg_shared_foundation_core)
if(TARGET swg_client_terrain)
    target_link_libraries(swg_client_sky PUBLIC swg_client_terrain)
endif()
target_compile_features(swg_client_sky PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_sky PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# the x87 blocks of this library as ml64 routines on x64 (cmake/SwgClientX87.cmake; nothing on x86)
if(TARGET swg_client_sky)
    swg_use_client_x87(swg_client_sky)
endif()
