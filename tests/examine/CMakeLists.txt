# Examine screens tests; every test name starts with "examine"
#   examine_unit_test     behaviour with hand-derived expectations (no client install, no assets)
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/examine) and add_subdirectory(tests/examine).
get_filename_component(SWG_EXAMINE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_examine AND TARGET swg_client_game_object_template)
    set(SWG_EXAMINE_TEST_LIBS swg_client_examine swg_client_ui_menu swg_client_ui_data swg_client_game_object_template swg_shared_object swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    set(SWG_EXAMINE_TEST_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_EXAMINE_ROOT}/tests/foundation)

    add_executable(examine_unit_test examine_unit_test.cpp)
    target_link_libraries(examine_unit_test PRIVATE ${SWG_EXAMINE_TEST_LIBS})
    target_include_directories(examine_unit_test PRIVATE ${SWG_EXAMINE_TEST_INCLUDES})
    add_test(NAME examine_unit_test COMMAND examine_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(examine_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(examine_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
