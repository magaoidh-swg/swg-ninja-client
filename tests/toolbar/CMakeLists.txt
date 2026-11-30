# HUD toolbar package tests; every test name starts with "toolbar"
#   toolbar_unit_test   CuiModifierManager, the duration text, UIVolumePage, SwgCuiButtonBar, SwgCuiAttributeModifiers (hand-derived expectations)
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/toolbar) and add_subdirectory(tests/toolbar).
get_filename_component(SWG_TOOLBAR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_toolbar)
    set(SWG_TOOLBAR_TEST_LIBS swg_client_toolbar swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    set(SWG_TOOLBAR_TEST_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_TOOLBAR_ROOT}/tests/foundation ${SWG_TOOLBAR_ROOT}/tests/cuiCore)
    add_executable(toolbar_unit_test toolbar_unit_test.cpp)
    target_link_libraries(toolbar_unit_test PRIVATE ${SWG_TOOLBAR_TEST_LIBS})
    target_include_directories(toolbar_unit_test PRIVATE ${SWG_TOOLBAR_TEST_INCLUDES})
    add_test(NAME toolbar_unit_test COMMAND toolbar_unit_test)
    set_tests_properties(toolbar_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(toolbar_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
