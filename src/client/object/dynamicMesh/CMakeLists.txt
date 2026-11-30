# swg_client_object_dynamic_mesh -- clientObject DynamicMeshAppearance and the plane split of a drawable (MeshSplitter):
# the pieces a destroyed ship breaks into.
#
# Top-level integration (after src/client, which defines swg_client_object):   add_subdirectory(src/client/object/dynamicMesh)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_object swg_client_shader_primitive_set swg_client_render_world swg_client_graphics_core swg_client_shader swg_shared_collision
            swg_shared_object swg_shared_math swg_shared_random swg_shared_diagnostics)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/object/dynamicMesh needs ${dep}")
    endif()
endforeach()

add_library(swg_client_object_dynamic_mesh STATIC
    MeshSplitter.cpp
    DynamicMeshAppearance.cpp)
target_include_directories(swg_client_object_dynamic_mesh PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_object_dynamic_mesh PUBLIC
    swg_client_object swg_client_shader_primitive_set swg_client_render_world swg_client_graphics_core swg_client_shader swg_shared_collision
    swg_shared_object swg_shared_math swg_shared_random swg_shared_diagnostics)
target_compile_features(swg_client_object_dynamic_mesh PUBLIC cxx_std_17)
swg_target_warnings(swg_client_object_dynamic_mesh)
