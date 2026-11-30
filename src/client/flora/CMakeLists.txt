# swg_client_flora -- ClientRadialFloraManager and the radial flora managers.
# Top-level integration: add_subdirectory(src/client/flora) after src/shared/terrain/appearance; add_subdirectory(water) in tests/CMakeLists.txt already covers the tests.
cmake_minimum_required(VERSION 3.16)
foreach(dep swg_shared_terrain_appearance swg_shared_object swg_shared_collision swg_shared_math swg_shared_random)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/flora needs ${dep}")
    endif()
endforeach()
add_library(swg_client_flora STATIC ClientRadialFloraManager.cpp)
target_include_directories(swg_client_flora PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_flora PUBLIC swg_shared_terrain_appearance swg_shared_object swg_shared_collision swg_shared_math swg_shared_random swg_shared_foundation_core)
target_compile_features(swg_client_flora PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_flora PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# the radial flora managers proper (ClientStaticRadialFloraManager, ClientDynamicRadialFloraManager with the flora render buckets); they need the render pipeline, so they
# are a library of their own (swg_client_flora, the base manager, stays device free)
if(TARGET swg_client_graphics_render AND TARGET swg_client_shader AND TARGET swg_client_render_world AND TARGET swg_client_terrain AND NOT TARGET swg_client_flora_radial)
    add_library(swg_client_flora_radial STATIC ClientStaticRadialFloraManager.cpp ClientDynamicRadialFloraManager.cpp)
    target_include_directories(swg_client_flora_radial PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_flora_radial PUBLIC swg_client_flora swg_client_terrain swg_client_render_world swg_client_graphics_render swg_client_graphics_core swg_client_shader
                          swg_shared_terrain_appearance swg_shared_object swg_shared_collision swg_shared_math swg_shared_random swg_shared_utility_services swg_shared_foundation_core)
    target_compile_features(swg_client_flora_radial PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_flora_radial PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
