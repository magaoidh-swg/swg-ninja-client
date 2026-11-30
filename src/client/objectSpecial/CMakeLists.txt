# swg_client_object_special -- the clientObject classes that are not the static-world appearances of src/client/object: the special appearances (Sprite, Ribbon, RibbonTrail,
# Trail, Beam, Marker, Shader; DynamicMeshAppearance lives in src/client/object/dynamicMesh), the objects (TimerObject; HardpointObject lives in src/client/object, ShadowBlobObject), the shadow system (ShadowManager, ShadowVolume, ShadowBlobManager) and
# ObjectListCamera.
#
# Integrate from src/client/CMakeLists.txt after object:   add_subdirectory(objectSpecial)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_object swg_client_shader_primitive_set swg_client_render_world swg_client_graphics_render swg_client_graphics_core swg_client_shader swg_client_dpvs
            swg_shared_object swg_shared_collision swg_shared_math swg_shared_file swg_shared_config swg_shared_utility_services swg_shared_foundation)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/objectSpecial needs ${dep}")
    endif()
endforeach()

add_library(swg_client_object_special STATIC
    TimerObject.cpp
    RibbonAppearance.cpp
    BeamAppearance.cpp
    BeamAppearanceTemplate.cpp
    SpriteAppearance.cpp
    SpriteAppearanceTemplate.cpp
    RibbonTrailAppearance.cpp
    TrailAppearance.cpp
    MarkerAppearanceTemplate.cpp
    MarkerAppearance.cpp
    ShadowManager.cpp
    ShadowBlobObject.cpp
    ShadowBlobManager.cpp
    ShadowVolume.cpp
    ObjectListCamera.cpp
    ShaderAppearance.cpp
    GlowAppearance.cpp
    SimpleAppearance.cpp
    SimplePolyPrimitive.cpp
    DynamicColorPolyPrimitive.cpp
    PortalBarrierAppearance.cpp
    ForceFieldAppearance.cpp
    WindControllers.cpp
    SetupClientObjectSpecial.cpp)
target_include_directories(swg_client_object_special PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_object_special PUBLIC
    swg_client_object swg_client_shader_primitive_set swg_client_render_world swg_client_graphics_render swg_client_graphics_core swg_client_shader swg_client_dpvs
    swg_shared_object swg_shared_collision swg_shared_math swg_shared_file swg_shared_config swg_shared_utility_services
    swg_shared_foundation_core swg_shared_foundation swg_shared_diagnostics
    swg_client_game_world swg_client_skeletal_appearance
    # PortalBarrierAppearance renders only while its BarrierObject is active
    swg_shared_collision_world
    # ShadowVolume reads [ClientImprovements] cachedShadowVolumes through the shared reader
    swg_shared_client_improvements)
target_compile_features(swg_client_object_special PUBLIC cxx_std_17)
swg_target_warnings(swg_client_object_special)

# swg_client_object_setup -- SetupClientObject::install (src/client/object/SetupClientObject.cpp).  The install runs the steps of
# both halves of the original clientObject library (the static-world appearances of swg_client_object and the special appearances / shadows of this
# library) in the original order, so it is built into its own library that links both (swg_client_object_special already depends on swg_client_object).
add_library(swg_client_object_setup STATIC ${CMAKE_CURRENT_SOURCE_DIR}/../object/SetupClientObject.cpp)
target_include_directories(swg_client_object_setup PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../object)
target_link_libraries(swg_client_object_setup PUBLIC swg_client_object swg_client_object_special swg_shared_utility_services)
target_compile_features(swg_client_object_setup PUBLIC cxx_std_17)
swg_target_warnings(swg_client_object_setup)

# the x87 blocks of this library as ml64 routines on x64 (cmake/SwgClientX87.cmake; nothing on x86)
if(TARGET swg_client_object_special)
    swg_use_client_x87(swg_client_object_special)
endif()
