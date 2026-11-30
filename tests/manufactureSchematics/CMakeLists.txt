# manufactureSchematics tests: ManufactureSchematicObject, ClientManufactureSchematicSynchronizedUi, MessageQueueCraftFillSlot and
# DraftSchematicGroupManager.
#   manufacture_unit_test   behaviour tests, no assets: Core3-layout MSCO 3 / 6 / 7 baselines and deltas written by an independent encoder, the
#                           notifications, the crafting commands, DraftSchematicGroupManager over synthetic datatables
# Top-level build only (needs the clientGame object classes):
#   cmake --build <build> --target manufacture_unit_test && ctest --test-dir <build> -R manufacture_
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_game_manufacture)
    message(FATAL_ERROR "tests/manufactureSchematics needs swg_client_game_manufacture (add_subdirectory(src/client/game/manufacture) first)")
endif()

get_filename_component(SWG_MS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

set(SWG_MS_LIBS swg_client_game_manufacture swg_shared_game_draft_schematic_group swg_client_game_crafting swg_client_game_object_template swg_client_game_object
                swg_shared_game_resource swg_shared_game_object_template swg_shared_object_template swg_shared_localization swg_shared_utility
                swg_shared_foundation_core swg_shared_config swg_shared_file swg_shared_debug)

enable_testing()

add_executable(manufacture_unit_test manufacture_unit_test.cpp)
target_link_libraries(manufacture_unit_test PRIVATE ${SWG_MS_LIBS})
target_include_directories(manufacture_unit_test PRIVATE ${SWG_MS_ROOT}/tests/foundation)
target_compile_features(manufacture_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(manufacture_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME manufacture_unit_test COMMAND manufacture_unit_test)
set_tests_properties(manufacture_unit_test PROPERTIES TIMEOUT 120)
