# CuiCraftManager + ResourceTypeManager tests; every test name starts with "w9_10_" (ctest regex)
#   w9_10_craft_manager_unit_test      CuiCraftManager behaviour with hand-derived expectations (scripted host, real ManufactureSchematicObject, in-memory string tables)
#   w9_10_resource_type_unit_test      ResourceTypeManager behaviour (real resource class tree, in-memory string tables)
# As part of the top-level build: add_subdirectory(src/client/game/resource), add_subdirectory(src/client/cuiGame/managers) and add_subdirectory in tests/CMakeLists.txt.
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W910_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_cui_managers AND TARGET swg_client_crafting AND TARGET swg_client_crafting_result AND TARGET swg_client_game_resource)
    set(SWG_W910_LIBS swg_client_cui_managers swg_client_game_resource swg_client_crafting swg_client_crafting_result swg_client_inventory swg_client_game_object_template swg_client_game_manufacture swg_shared_object
                      swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    set(SWG_W910_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W910_ROOT}/tests/foundation ${SWG_W910_ROOT}/tests/inventory ${SWG_W910_ROOT}/tests/crafting)

    function(swg_w910_test name)
        add_executable(${name} ${name}.cpp)
        target_link_libraries(${name} PRIVATE ${SWG_W910_LIBS})
        target_include_directories(${name} PRIVATE ${SWG_W910_INCLUDES})
        add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
        set_tests_properties(${name} PROPERTIES TIMEOUT 180)
        if(MSVC)
            target_compile_options(${name} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
        endif()
    endfunction()

    swg_w910_test(w9_10_craft_manager_unit_test)
    swg_w910_test(w9_10_resource_type_unit_test)
endif()
