# swg_client_object -- the clientObject appearance classes of the static world: MeshAppearance(Template), DetailAppearance(Template),
# ComponentAppearance(Template), the SetupClientObject registration subset and the services / DPVS seams they need.
# The drawable part (ShaderPrimitiveSet) is src/client/graphics/shaderPrimitiveSet.
#
# Integrate from src/client/CMakeLists.txt after graphics/shaderPrimitiveSet and game/object:   add_subdirectory(object)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_shader_primitive_set swg_client_render_world swg_client_graphics_render swg_client_graphics_core swg_client_shader swg_client_dpvs
            swg_shared_object swg_shared_collision swg_shared_math swg_shared_file swg_shared_config swg_shared_utility swg_shared_utility_services swg_shared_foundation)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/object needs ${dep}")
    endif()
endforeach()

add_library(swg_client_object STATIC
    ClientObjectServices.cpp
    MeshAppearanceTemplate.cpp
    MeshAppearance.cpp
    DetailAppearanceTemplate.cpp
    DetailAppearance.cpp
    ComponentAppearanceTemplate.cpp
    ComponentAppearance.cpp
    HardpointObject.cpp                      # HardpointObject
    InteriorEnvironmentBlock.cpp             # InteriorEnvironmentBlock(Data)
    InteriorEnvironmentBlockManager.cpp)     # InteriorEnvironmentBlockManager
target_include_directories(swg_client_object PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_object PUBLIC
    swg_client_shader_primitive_set swg_client_render_world swg_client_graphics_render swg_client_graphics_core swg_client_shader swg_client_dpvs
    swg_shared_object swg_shared_collision swg_shared_math swg_shared_file swg_shared_config swg_shared_utility swg_shared_utility_services
    swg_shared_foundation_core swg_shared_foundation)
target_compile_features(swg_client_object PUBLIC cxx_std_17)
swg_target_warnings(swg_client_object)
