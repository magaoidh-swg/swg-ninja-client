# swg_client_shader_primitive_set -- ShaderPrimitiveSetTemplate (+ LocalShaderPrimitiveTemplate, Simple/BucketedCollisionData) and
# ShaderPrimitiveSet (LocalShaderPrimitive): the drawable part of .msh meshes.
#
# Integrate from src/client/CMakeLists.txt after graphics/core/render:   add_subdirectory(graphics/shaderPrimitiveSet)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_graphics_core swg_client_shader swg_client_graphics_render swg_shared_object swg_shared_collision swg_shared_math swg_shared_file swg_shared_foundation
            swg_shared_fast_collision)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/graphics/shaderPrimitiveSet needs ${dep}")
    endif()
endforeach()

add_library(swg_client_shader_primitive_set STATIC
    ShaderPrimitiveSetTemplate.cpp
    ShaderPrimitiveSet.cpp)
target_include_directories(swg_client_shader_primitive_set PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_shader_primitive_set PUBLIC
    swg_client_graphics_render swg_client_graphics_core swg_client_shader
    swg_shared_object swg_shared_collision swg_shared_math swg_shared_file swg_shared_config swg_shared_foundation_core swg_shared_foundation
    swg_shared_memory    # the SIDX gate reads MemoryManager::getLimit
    swg_shared_fast_collision)   # [ClientImprovements] fastCollision, the triangle trees of the collision data
target_compile_features(swg_client_shader_primitive_set PUBLIC cxx_std_17)
swg_target_warnings(swg_client_shader_primitive_set)
