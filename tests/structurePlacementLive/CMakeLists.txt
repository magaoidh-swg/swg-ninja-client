# Tests of placing structures live: the EnterStructurePlacementModeMessage, SwgCuiStructurePlacement with the StructurePlacementCamera as camera 6 of
# the GroundScene, the footprint outline on the terrain, the lot checks, rotation and the placeStructure command.  Every test name starts with "w13_03_" (ctest -R w13_03_).
#   w13_03_placement_unit_test  the bytes of the Core3 server, the placeStructure command text, camera 6 and its input map, the factory footprint seam, the StructureSeams
#                                 and SwgCuiStructureBindings services (asset free)
# As part of the top-level build: add_subdirectory(tests/structurePlacementLive) (after tests/swgCuiAuctionTransactions).
get_filename_component(SWG_W1303_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_swgcui_structure_bindings AND TARGET swg_client_game_core AND TARGET swg_client_game_structure)
    add_executable(w13_03_placement_unit_test w13_03_placement_unit_test.cpp)
    target_link_libraries(w13_03_placement_unit_test PRIVATE swg_client_swgcui_structure_bindings swg_client_swgcui_structure swg_client_game_core swg_client_game_structure
        swg_client_game_structure_placement swg_client_game_object_template swg_shared_network_messages_world swg_shared_object swg_shared_utility swg_shared_file swg_shared_config
        swg_shared_diagnostics)
    target_include_directories(w13_03_placement_unit_test PRIVATE ${SWG_W1303_ROOT}/tests/foundation)
    add_test(NAME w13_03_placement_unit_test COMMAND w13_03_placement_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w13_03_placement_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w13_03_placement_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
        target_link_options(w13_03_placement_unit_test PRIVATE /MAP)
    endif()
endif()
