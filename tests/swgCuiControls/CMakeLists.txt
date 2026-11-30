# Tests of the controls window: the keymap, the command browser and the macro editor.
#   w9_16_unit_test    the input scheme residual, the key / shift name texts (CuiKeymap over a hand built inputnames.iff), the tab names and the icon key order
get_filename_component(SWG_W916_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_cui_command AND TARGET swg_client_cui_controls)
    set(SWG_W916_LIBS swg_client_cui_command swg_client_cui_controls swg_client_cui_settings swg_client_toolbar swg_client_game_camera swg_shared_utility swg_shared_utility_services
        swg_shared_config swg_shared_file swg_shared_diagnostics)

    add_executable(w9_16_unit_test w9_16_unit_test.cpp)
    target_link_libraries(w9_16_unit_test PRIVATE ${SWG_W916_LIBS})
    target_include_directories(w9_16_unit_test PRIVATE ${SWG_W916_ROOT}/tests/foundation)
    add_test(NAME w9_16_unit_test COMMAND w9_16_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w9_16_unit_test PROPERTIES TIMEOUT 300)
    if(MSVC)
        target_compile_options(w9_16_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
