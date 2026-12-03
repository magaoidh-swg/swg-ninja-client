# uiScale: [ClientImprovements] uiScale, the size of the 2D interface (src/client/userInterface/UiScale.h; docs/improvements.md "Interface scale").  ctest -R "^ui_scale_"
#   ui_scale_unit   the exe's reader (ClientImprovements::getUiScale: default, enabled=0, words, clamps) agrees with the setup page's VisualQuality::normalize for every
#                   value; the applied percent (the 800 x 600 floor of the interface's screen); the interface screen's size; the conversions both ways (identity at
#                   100 %, the pixel under a pixel's centre, round trips); the vertex writer's scaling and the mouse's conversion through the UI's own entry points
cmake_minimum_required(VERSION 3.16)

if(TARGET swg_client_userinterface AND TARGET swg_shared_client_improvements)
    add_executable(ui_scale_unit_test ui_scale_unit_test.cpp)
    target_link_libraries(ui_scale_unit_test PRIVATE swg_client_userinterface swg_shared_client_improvements swg_shared_config swg_shared_debug)
    target_include_directories(ui_scale_unit_test PRIVATE ${CMAKE_SOURCE_DIR}/tests/foundation)
    if(TARGET swg_client_setup_logic)
        target_link_libraries(ui_scale_unit_test PRIVATE swg_client_setup_logic)
        target_include_directories(ui_scale_unit_test PRIVATE ${CMAKE_SOURCE_DIR}/src/game/client/application/SwgClientSetup)
        target_compile_definitions(ui_scale_unit_test PRIVATE UI_SCALE_TEST_HAS_SETUP=1)
    endif()
    if(MSVC)
        target_compile_options(ui_scale_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME ui_scale_unit COMMAND ui_scale_unit_test)
    set_tests_properties(ui_scale_unit PROPERTIES TIMEOUT 120)
endif()
