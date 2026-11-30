# Sky tests: the drawable half of the sky (src/client/environment/sky).
#
#   sky_render_unit_test    behaviour tests that need no client install: WeatherManager (wind, callbacks), the SkyBoxAppearance debug flag, the SkyHooks wiring
cmake_minimum_required(VERSION 3.16)

if(TARGET swg_client_sky)
    add_executable(sky_render_unit_test sky_render_unit_test.cpp)
    target_link_libraries(sky_render_unit_test PRIVATE swg_client_sky swg_shared_config swg_shared_file)
    target_include_directories(sky_render_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(sky_render_unit_test PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
    if(MSVC)
        target_compile_options(sky_render_unit_test PRIVATE /W4 /utf-8 /wd4100)
    endif()
    add_test(NAME sky_render_unit_test COMMAND sky_render_unit_test)
    set_tests_properties(sky_render_unit_test PROPERTIES TIMEOUT 300)
endif()
