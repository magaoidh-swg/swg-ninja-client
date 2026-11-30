# selling / buying, vendors and structures tests; every test name starts with "w9_14_"
#   w9_14_transactions_unit_test  SwgCuiAuctionBid / Buy / Details / VendorSetPrice / Vendor and the factory registrations: hand derived expectations, driven by the real
#                                 AuctionManagerClient (the messages it sends are compared with the BidAuctionMessage bytes), CuiMessageBox and CuiMediatorFactory; the list
#                                 panes are recording stand-ins
#   w9_14_structure_unit_test     the footprint cell -> lot mapping of StructurePlacementCamera against LotManager::canPlace, the rotation keys, the placeStructure command,
#                                 SwgCuiStructurePlacement activation, the SwgCuiStructureHost defaults
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/auction), add_subdirectory(src/client/swgUserInterface/structure) and
# add_subdirectory(tests/swgCuiAuctionTransactions).
get_filename_component(SWG_TX_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_swgcui_auction AND TARGET swg_client_swgcui_structure AND TARGET swg_client_game_object_template)
    set(SWG_TX_TEST_LIBS swg_client_swgcui_auction swg_client_swgcui_structure swg_client_game_object_template swg_shared_object swg_shared_utility swg_shared_file
        swg_shared_config swg_shared_diagnostics)
    set(SWG_TX_TEST_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_TX_ROOT}/tests/foundation ${SWG_TX_ROOT}/tests/commerceManagers ${SWG_TX_ROOT}/tests/swgCuiAuction)

    foreach(name w9_14_transactions_unit_test w9_14_structure_unit_test)
        add_executable(${name} ${name}.cpp)
        target_link_libraries(${name} PRIVATE ${SWG_TX_TEST_LIBS})
        target_include_directories(${name} PRIVATE ${SWG_TX_TEST_INCLUDES})
        add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
        set_tests_properties(${name} PROPERTIES TIMEOUT 120)
        if(MSVC)
            target_link_options(${name} PRIVATE /MAP)
        endif()
        if(MSVC)
            target_compile_options(${name} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
        endif()
    endforeach()
endif()
