# CustomizableShaderTemplate ('CSHD') / CustomizableShader tests.  Built as part of the top-level project (tests/CMakeLists.txt:
# add_subdirectory(customizableShader)); needs swg_client_customizable_shader.
#
#   cshd_unit_test         behaviour tests on hand-built CSHD images (0000 / 0001, variables, operations, CustomizationData binding, hue info, failures)
if(NOT TARGET swg_client_customizable_shader)
    return()
endif()

get_filename_component(SWG_CSHD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

function(swg_cshd_test_target name)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CSHD_ROOT}/tests/clientShader ${SWG_CSHD_ROOT}/tests/foundation
        ${SWG_CSHD_ROOT}/src/client/graphics/ClientGraphics)
    target_compile_definitions(${name} PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /utf-8)
    endif()
endfunction()

add_executable(cshd_unit_test cshd_unit_test.cpp)
target_link_libraries(cshd_unit_test PRIVATE swg_client_customizable_shader)
swg_cshd_test_target(cshd_unit_test)
add_test(NAME cshd_unit_test COMMAND cshd_unit_test)
set_tests_properties(cshd_unit_test PROPERTIES TIMEOUT 120)
