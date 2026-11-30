# Crafting draft / assembly page tests: SwgCuiCraftDraft / SwgCuiCraftAssembly (+ filters) / SwgCuiCraftAssemblyDialogOption /
# SwgCuiContainerProviderDraft / CraftSlotMatch.  Every test name starts with "crafting":
#   crafting_unit_test          behaviour with hand-derived expectations (no assets)
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/crafting) and add_subdirectory(tests/crafting).
get_filename_component(SWG_CRAFTING_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_crafting AND TARGET swg_client_game_object_template)
    set(SWG_CRAFTING_TEST_LIBS swg_client_crafting swg_client_inventory swg_client_game_object_template swg_shared_object swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    set(SWG_CRAFTING_TEST_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CRAFTING_ROOT}/tests/foundation ${SWG_CRAFTING_ROOT}/tests/inventory)

    add_executable(crafting_unit_test crafting_unit_test.cpp)
    target_link_libraries(crafting_unit_test PRIVATE ${SWG_CRAFTING_TEST_LIBS})
    target_include_directories(crafting_unit_test PRIVATE ${SWG_CRAFTING_TEST_INCLUDES})
    add_test(NAME crafting_unit_test COMMAND crafting_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(crafting_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(crafting_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
