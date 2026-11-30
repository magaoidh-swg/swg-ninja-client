# Blueprint texture renderer tests.  Built as part of the top-level project
# (tests/CMakeLists.txt: add_subdirectory(blueprintTextureRenderer)); needs swg_client_blueprint_texture_renderer.
#
#   blueprint_unit_test         behaviour tests on hand-built 'BTRT' images: loader, variables, conditions / operations, render command stream, shared renderers,
#                               BlueprintTextureRenderer state machine with CustomizationData and the TextureRendererManager
if(NOT TARGET swg_client_blueprint_texture_renderer)
    return()
endif()

get_filename_component(SWG_BP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

function(swg_bp_test_target name)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_BP_ROOT}/tests/customizableShader ${SWG_BP_ROOT}/tests/clientShader
        ${SWG_BP_ROOT}/tests/clientGraphics ${SWG_BP_ROOT}/src/client/graphics/ClientGraphics)
    target_compile_definitions(${name} PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /utf-8 /wd4100)
    endif()
endfunction()

add_executable(blueprint_unit_test blueprint_unit_test.cpp)
target_link_libraries(blueprint_unit_test PRIVATE swg_client_blueprint_texture_renderer swg_client_customizable_shader swg_client_graphics_render swg_shared_config)
swg_bp_test_target(blueprint_unit_test)
target_link_options(blueprint_unit_test PRIVATE /MAP)
add_test(NAME blueprint_unit_test COMMAND blueprint_unit_test)
set_tests_properties(blueprint_unit_test PROPERTIES TIMEOUT 120)
