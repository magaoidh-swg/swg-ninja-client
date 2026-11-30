# Inventory screens tests: SwgCuiInventory / SwgCuiInventoryContainer (Icons, Details, details table model) and
# SwgCuiAttachmentList.  Every test name starts with "inventory":
#   inventory_unit_test         behaviour with hand-derived expectations (no client install, no assets)
# InventoryTestSupport.h is shared with other test directories.
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/inventory) and add_subdirectory(tests/inventory).
get_filename_component(SWG_INVENTORY_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_inventory AND TARGET swg_client_game_object_template)
    set(SWG_INVENTORY_TEST_LIBS swg_client_inventory swg_client_game_object_template swg_shared_object swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    set(SWG_INVENTORY_TEST_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_INVENTORY_ROOT}/tests/foundation)

    add_executable(inventory_unit_test inventory_unit_test.cpp)
    target_link_libraries(inventory_unit_test PRIVATE ${SWG_INVENTORY_TEST_LIBS})
    target_include_directories(inventory_unit_test PRIVATE ${SWG_INVENTORY_TEST_INCLUDES})
    add_test(NAME inventory_unit_test COMMAND inventory_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(inventory_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(inventory_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
