# Options and settings tests.  One ctest regex selects all of them
#   w8_17_settings_unit_test   ConfigClientUserInterface / CuiPreferences / CuiSettings behaviour
#   w8_17_options_unit_test    the options window controls / settings seam / AFK + alarm panes on synthetic pages
get_filename_component(SWG_W817_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_cui_settings)
    add_executable(w8_17_settings_unit_test w8_17_settings_unit_test.cpp)
    target_link_libraries(w8_17_settings_unit_test PRIVATE swg_client_cui_settings swg_shared_utility swg_shared_utility_services swg_shared_config swg_shared_file swg_shared_diagnostics)
    target_include_directories(w8_17_settings_unit_test PRIVATE ${SWG_W817_ROOT}/tests/foundation)
    add_test(NAME w8_17_settings_unit_test COMMAND w8_17_settings_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w8_17_settings_unit_test PROPERTIES TIMEOUT 300)
    if(MSVC)
        target_compile_options(w8_17_settings_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

# the options window (src/client/swgUserInterface/options)
if(TARGET swg_client_cui_options)
    set(SWG_W817_OPT_LIBS swg_client_cui_options swg_client_cui_settings swg_shared_utility swg_shared_utility_services swg_shared_config swg_shared_file swg_shared_diagnostics)

    add_executable(w8_17_options_unit_test w8_17_options_unit_test.cpp)
    target_link_libraries(w8_17_options_unit_test PRIVATE ${SWG_W817_OPT_LIBS})
    target_include_directories(w8_17_options_unit_test PRIVATE ${SWG_W817_ROOT}/tests/foundation)
    add_test(NAME w8_17_options_unit_test COMMAND w8_17_options_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w8_17_options_unit_test PROPERTIES TIMEOUT 300)
    if(MSVC)
        target_compile_options(w8_17_options_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
