# CuiDragInfo / CuiIconManager tests; every test name starts with "cuiicons":
#   cuiicons_unit_test   behaviour with hand-derived expectations (no assets)
# As part of the top-level build: add_subdirectory(src/client/cuiGame/icons) and add_subdirectory(tests/cuiIcons).
get_filename_component(SWG_CUIICONS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_cui_icons AND TARGET swg_client_game_object_template)
    add_executable(cuiicons_unit_test cuiicons_unit_test.cpp)
    target_link_libraries(cuiicons_unit_test PRIVATE swg_client_cui_icons swg_client_game_object_template swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(cuiicons_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CUIICONS_ROOT}/tests/foundation)
    add_test(NAME cuiicons_unit_test COMMAND cuiicons_unit_test)
    set_tests_properties(cuiicons_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(cuiicons_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
