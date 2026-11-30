# spaceVisuals tests: NebulaVisualQuad / ShaderGroup, ZoneMapObject maths, DustAppearance, hooks.
#   space_visuals_unit_test   asset free behaviour tests
# As part of the top-level build: add_subdirectory(src/client/game/spaceVisuals), add_subdirectory(tests/spaceVisuals).
cmake_minimum_required(VERSION 3.16)
if(NOT TARGET swg_client_game_space_visuals)
    message(FATAL_ERROR "tests/spaceVisuals needs swg_client_game_space_visuals")
endif()
get_filename_component(SWG_SV_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_executable(space_visuals_unit_test space_visuals_unit_test.cpp)
target_link_libraries(space_visuals_unit_test PRIVATE swg_client_game_space_visuals)
target_include_directories(space_visuals_unit_test PRIVATE ${SWG_SV_ROOT}/tests/foundation)
target_compile_definitions(space_visuals_unit_test PRIVATE NOMINMAX)
if(MSVC)
    target_compile_options(space_visuals_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME space_visuals_unit_test COMMAND space_visuals_unit_test)
set_tests_properties(space_visuals_unit_test PROPERTIES TIMEOUT 120)
