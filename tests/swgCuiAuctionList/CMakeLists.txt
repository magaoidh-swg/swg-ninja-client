# bazaar list tests; every test name starts with "swgcuiauctionlist_"
#   swgcuiauctionlist_unit_test    SwgCuiAuctionListPane / SwgCuiAuctionListView / the type tree builder with hand derived expectations, driven by the real AuctionManagerClient,
#                                  CuiAuctionManager, UITable and the filter; the requests the lists send are compared byte for byte with the manager's own messages
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/auction) and add_subdirectory(tests/swgCuiAuctionList).
get_filename_component(SWG_AUCTIONLIST_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_swgcui_auction AND TARGET swg_client_game_object_template)
    set(SWG_AUCTIONLIST_TEST_LIBS swg_client_swgcui_auction swg_client_game_object_template swg_shared_object swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    set(SWG_AUCTIONLIST_TEST_INCLUDES ${SWG_AUCTIONLIST_ROOT}/tests/swgCuiAuction ${SWG_AUCTIONLIST_ROOT}/tests/foundation ${SWG_AUCTIONLIST_ROOT}/tests/commerceManagers)

    add_executable(swgcuiauctionlist_unit_test swgcuiauctionlist_unit_test.cpp)
    target_link_libraries(swgcuiauctionlist_unit_test PRIVATE ${SWG_AUCTIONLIST_TEST_LIBS})
    target_include_directories(swgcuiauctionlist_unit_test PRIVATE ${SWG_AUCTIONLIST_TEST_INCLUDES})
    add_test(NAME swgcuiauctionlist_unit_test COMMAND swgcuiauctionlist_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(swgcuiauctionlist_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(swgcuiauctionlist_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
