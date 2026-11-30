# swg_client_environment -- clientTerrain's environment half: EnvironmentBlock(Manager), the colour ramp image, PlanetAppearanceTemplate, the
# star field data, GroundEnvironment (data, time of day, lighting blend) and CelestialObject.
#
# Standalone:  add_subdirectory(src/client/environment) after src/shared libraries, src/shared/utility, src/shared/object, src/client/graphics/core.
# Top-level integration (exact lines, after add_subdirectory(src/client/audio)):
#     add_subdirectory(src/client/environment)
#     add_subdirectory(src/client/game/music)
#     add_subdirectory(tests/environment)       (in tests/CMakeLists.txt)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_foundation_core swg_shared_file swg_shared_config swg_shared_math swg_shared_random swg_shared_utility swg_shared_object swg_client_graphics_core swg_client_shader swg_client_audio)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/environment needs ${dep}: add the src/shared libraries and src/client/graphics/core first")
    endif()
endforeach()

add_library(swg_client_environment STATIC
    EnvironmentExternals.cpp
    EnvironmentRampImage.cpp
    EnvironmentBlock.cpp
    EnvironmentBlockManager.cpp
    PlanetAppearanceTemplate.cpp
    StarField.cpp
    GroundEnvironmentData.cpp
    TerrainEnvironmentConfig.cpp
    EnvironmentLight.cpp
    CelestialObject.cpp
    GroundEnvironmentExternals.cpp
    GroundEnvironment.cpp)
target_include_directories(swg_client_environment PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_environment PUBLIC
    swg_shared_foundation_core swg_shared_file swg_shared_config swg_shared_math swg_shared_random swg_shared_utility swg_shared_object
    swg_client_graphics_core swg_client_shader swg_client_audio swg_shared_utility_services)
target_compile_features(swg_client_environment PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_environment PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
