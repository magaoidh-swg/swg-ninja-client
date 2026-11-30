# clientTextureRenderer core tests.  Built as part of the top-level project
# (tests/CMakeLists.txt: add_subdirectory(textureRenderer)); needs swg_client_texture_renderer.
#
#   texture_renderer_unit_test   behaviour tests: TextureRendererList (loaders, cache, reference counting), TextureRendererManager queue, TextureRenderer,
#                                TextureRendererShaderPrimitive (delegation, texture assignment, ownership), SetupClientTextureRenderer
if(NOT TARGET swg_client_texture_renderer)
    return()
endif()

get_filename_component(SWG_TR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

function(swg_tr_test_target name)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_TR_ROOT}/tests/customizableShader ${SWG_TR_ROOT}/tests/clientShader
        ${SWG_TR_ROOT}/tests/foundation ${SWG_TR_ROOT}/src/client/graphics/ClientGraphics)
    target_compile_definitions(${name} PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /utf-8)
    endif()
endfunction()

add_executable(texture_renderer_unit_test texture_renderer_unit_test.cpp)
target_link_libraries(texture_renderer_unit_test PRIVATE swg_client_texture_renderer)
swg_tr_test_target(texture_renderer_unit_test)
add_test(NAME texture_renderer_unit_test COMMAND texture_renderer_unit_test)
set_tests_properties(texture_renderer_unit_test PROPERTIES TIMEOUT 120)
