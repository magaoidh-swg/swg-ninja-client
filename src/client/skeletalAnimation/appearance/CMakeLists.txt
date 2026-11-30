# Skeletal APPEARANCE layer: Skeleton (+ Segment / Hardpoint / SkeletonTransformNameMap, pose evaluation),
# SkeletalAppearanceTemplate (.sat), CharacterLodManager, OwnerProxyShader(Template) and the non-drawing half of SkeletalAppearance2.
#
# Integrate from the top level with (after src/client/skeletalAnimation/controller and src/client/skeletalAnimation/mesh):
#     add_subdirectory(src/client/skeletalAnimation/appearance)
#     add_subdirectory(tests/skeletalAppearance)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_skeletal_animation swg_client_skeletal_mesh swg_client_animation_controller swg_client_animation_state_graph swg_client_animation swg_shared_object
            swg_client_object swg_client_graphics_core swg_client_graphics_render swg_client_shader swg_client_shader_primitive_set swg_shared_customization_data swg_shared_utility_services swg_shared_random
            swg_client_customizable_shader swg_shared_collision swg_shared_math swg_shared_file swg_shared_foundation swg_shared_foundation_core swg_shared_config)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/skeletalAnimation/appearance needs ${dep}")
    endif()
endforeach()

if(NOT TARGET swg_client_skeletal_appearance)
    add_library(swg_client_skeletal_appearance STATIC
        Skeleton.cpp
        LodDistanceTable.cpp
        SkeletalAppearanceTemplate.cpp
        CustomizationDataAdapter.cpp
        SkeletalAppearance2.cpp
        SkeletalAppearance2Lod.cpp
        SkeletalAppearance2Render.cpp
        CharacterLodManager.cpp
        OwnerProxyShader.cpp
    SoftwareBlendSkeletalShaderPrimitive.cpp      # the draw side of SkeletalAppearance2
    SetupClientSkeletalAnimationFull.cpp          # the complete SetupClientSkeletalAnimation::install
    FullGeometrySkeletalAppearanceBatchRenderer.cpp)   # the batch renderer of small skeletal appearances
    target_include_directories(swg_client_skeletal_appearance PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_skeletal_appearance PUBLIC swg_client_skeletal_animation swg_client_skeletal_mesh swg_client_animation_controller swg_client_animation_state_graph
                          swg_client_animation swg_client_object swg_client_graphics_core swg_client_graphics_render swg_client_shader swg_client_shader_primitive_set swg_shared_object
                          swg_shared_customization_data swg_shared_utility_services swg_shared_random swg_shared_collision swg_shared_math swg_shared_file swg_shared_foundation
                          swg_shared_foundation_core swg_shared_config
                          swg_shared_client_improvements   # final (improved): [ClientImprovements] gpuSkinning through the shared reader
                          swg_client_customizable_shader   # the representative colour of a batched primitive (asks the CustomizableShader)
                          swg_client_texture_renderer)   # the texture renderers (TextureRendererList / TextureRendererShaderPrimitive)
    target_compile_features(swg_client_skeletal_appearance PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_skeletal_appearance PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
