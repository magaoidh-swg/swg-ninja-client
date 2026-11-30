# secure trade / resource splitter tests; every test name starts with "swgcuitrade_"
#   swgcuitrade_unit_test    SwgCuiContainerProviderTrade / SwgCuiTrade / SwgCuiTrade::Panel / SwgCuiResourceSplitter / the factory registrations, hand-derived expectations,
#                            driven by the real ClientSecureTradeManager (no client install needed)
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/trade) and add_subdirectory(tests/swgCuiTrade).
get_filename_component(SWG_TRADE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_swgcui_trade AND TARGET swg_client_game_object_template)
    set(SWG_TRADE_TEST_LIBS swg_client_swgcui_trade swg_client_game_object_template swg_shared_object swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    set(SWG_TRADE_TEST_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_TRADE_ROOT}/tests/foundation)

    add_executable(swgcuitrade_unit_test swgcuitrade_unit_test.cpp)
    target_link_libraries(swgcuitrade_unit_test PRIVATE ${SWG_TRADE_TEST_LIBS})
    target_include_directories(swgcuitrade_unit_test PRIVATE ${SWG_TRADE_TEST_INCLUDES})
    add_test(NAME swgcuitrade_unit_test COMMAND swgcuitrade_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(swgcuitrade_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(swgcuitrade_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
