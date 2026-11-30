# Crafting result tests; every test name starts with "w8_16_" (ctest regex):
#   w8_16_craft_unit_test    SwgCuiCraftExperiment (+Attrib), SwgCuiCraftOption, SwgCuiCraftSummary, SwgCuiCraftCustomize and CraftingResultSetup on pages built from text (the
#                            real UIButton / UIText / UIComposite / UITextbox / UISliderbar / UITable ...), a scripted CraftResultHost and in-memory string tables; hand-derived
#                            expectations (percent windows, bar widths, risk formula, button flows)
# As part of the top-level build: add_subdirectory(craftingResult) in tests/CMakeLists.txt.
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W816_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET swg_client_crafting_result)
    message(FATAL_ERROR "tests/craftingResult needs swg_client_crafting_result (add_subdirectory(src/client/swgUserInterface/craftingResult) first)")
endif()

function(swg_w816_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE swg_client_crafting_result swg_client_game_object swg_client_game_object_template swg_shared_utility swg_shared_file swg_shared_config
                                          swg_shared_diagnostics)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W816_ROOT}/tests/foundation)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endfunction()

swg_w816_test(w8_16_craft_unit_test)
