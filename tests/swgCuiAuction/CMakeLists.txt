# bazaar browse tests; every test name starts with "swgcuiauction_"
#   swgcuiauction_unit_test     CuiAuctionManager / SwgCuiAuctionPaneTableModel / SwgCuiAuctionListBase + SwgCuiAuctionList / SwgCuiAuctionFilter / the factory registration,
#                               hand derived expectations, driven by the real AuctionManagerClient; the list panes and the type tree are recording stand-ins
#   swgcuiauction_binding_test  AuctionManagerClientBinding: the AuctionManagerClient::Host bound to the game, the network and CuiAuctionManager
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/auction) and add_subdirectory(tests/swgCuiAuction).
get_filename_component(SWG_AUCTION_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_swgcui_auction AND TARGET swg_client_game_object_template)
    set(SWG_AUCTION_TEST_LIBS swg_client_swgcui_auction swg_client_game_object_template swg_shared_object swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    set(SWG_AUCTION_TEST_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_AUCTION_ROOT}/tests/foundation ${SWG_AUCTION_ROOT}/tests/commerceManagers)

    add_executable(swgcuiauction_unit_test swgcuiauction_unit_test.cpp)
    target_link_libraries(swgcuiauction_unit_test PRIVATE ${SWG_AUCTION_TEST_LIBS})
    target_include_directories(swgcuiauction_unit_test PRIVATE ${SWG_AUCTION_TEST_INCLUDES})
    add_test(NAME swgcuiauction_unit_test COMMAND swgcuiauction_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(swgcuiauction_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(swgcuiauction_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()

    if(TARGET swg_client_cui_commerce_binding)
        add_executable(swgcuiauction_binding_test swgcuiauction_binding_test.cpp)
        target_link_libraries(swgcuiauction_binding_test PRIVATE swg_client_cui_commerce_binding ${SWG_AUCTION_TEST_LIBS})
        target_include_directories(swgcuiauction_binding_test PRIVATE ${SWG_AUCTION_TEST_INCLUDES})
        add_test(NAME swgcuiauction_binding_test COMMAND swgcuiauction_binding_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
        set_tests_properties(swgcuiauction_binding_test PROPERTIES TIMEOUT 120)
        if(MSVC)
            target_compile_options(swgcuiauction_binding_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
        endif()
    endif()
endif()
