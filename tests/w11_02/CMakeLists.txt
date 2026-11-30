# Tests of the inventory code (ContainerInterface transfers, CuiInventoryManager equip / unequip / pickup / drop, CuiDragManager).
# Every test name starts with "w11_02_" (ctest -R w11_02_).
#   w11_02_unit_test     behaviour with hand derived expectations on real ClientObjects / containers (no assets)
# As part of the top-level build: add_subdirectory(tests/w11_02) (after src/client/cuiGame/icons, src/client/game/object).
get_filename_component(SWG_W1102_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_cui_icons AND TARGET swg_client_game_object_template)
    set(SWG_W1102_LIBS swg_client_cui_icons swg_client_cui_managers swg_client_game_object swg_client_game_object_template swg_shared_object swg_shared_utility swg_shared_file
        swg_shared_config swg_shared_diagnostics)

    add_executable(w11_02_unit_test w11_02_unit_test.cpp)
    target_link_libraries(w11_02_unit_test PRIVATE ${SWG_W1102_LIBS})
    target_include_directories(w11_02_unit_test PRIVATE ${SWG_W1102_ROOT}/tests/foundation)
    add_test(NAME w11_02_unit_test COMMAND w11_02_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w11_02_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w11_02_unit_test PRIVATE /W4 /wd4458 /wd4121 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
