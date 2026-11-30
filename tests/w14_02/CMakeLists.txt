# Tests (crafting stations, tools and results).  Every test name starts with "w14_02_" (ctest -R w14_02_).  Part of the top-level build: add_subdirectory(tests/w14_02).
#   w14_02_crafting_unit_test   TangibleObject::startCrafting / stopCrafting / getCraftingManfSchematic type tests and the CraftingToolSyncUi baseline, the CuiCraftManagerHost
#                               defaults, CraftResultManagerHost random draw / datapad, the ResourceIconBinding provider semantics
get_filename_component(SWG_W14_02_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_crafting_result OR NOT TARGET swg_client_game_crafting_bindings)
    message(STATUS "tests/w14_02: swg_client_crafting_result / swg_client_game_crafting_bindings not configured -- skipped")
    return()
endif()

set(SWG_W14_02_INCLUDES ${SWG_W14_02_ROOT}/tests/foundation ${SWG_W14_02_ROOT}/tests/clientObject ${SWG_W14_02_ROOT}/tests/common ${SWG_W14_02_ROOT}/tests/objectSpecial ${SWG_W14_02_ROOT}/tests/clientGraphics)
set(SWG_W14_02_LIBS swg_client_crafting_result swg_client_game_crafting_bindings swg_client_cui_managers swg_client_game_object swg_client_game_object_template
    swg_shared_localization swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)

function(swg_w14_02_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE ${SWG_W14_02_LIBS})
    target_include_directories(${name} PRIVATE ${SWG_W14_02_INCLUDES} ${SWG_W14_02_ROOT}/src/client/graphics/ClientGraphics)
    target_compile_definitions(${name} PRIVATE NOMINMAX)
    target_compile_features(${name} PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endfunction()

swg_w14_02_test(w14_02_crafting_unit_test)
add_test(NAME w14_02_crafting_unit_test COMMAND w14_02_crafting_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w14_02_crafting_unit_test PROPERTIES TIMEOUT 180)
