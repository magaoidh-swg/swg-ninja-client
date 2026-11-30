# tests: the ticket terminal's interplanetary purchase.  Every test name starts with "w26_05_" (ctest -R ^w26_05_).  Part of the test build:
# tests/CMakeLists.txt add_subdirectory.
#   w26_05_ticket_interplanetary_test   SwgCuiTicketPurchase with a 16 x 16 fare matrix in the layout of datatables/travel/travel.iff and PlanetTravelPointListResponse
#                                       packets in the byte layout Core3 writes them (enabled zones with their points, disabled zones with one nameless point): Theed -> Coronet / Bestine,
#                                       one way and round trip, the planet list the window asks for, and the command the Buy button builds
get_filename_component(SWG_W26_05_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(TARGET swg_client_cui_travel)
    set(SWG_W26_05_LIBS swg_client_cui_travel swg_client_game_object swg_client_game_object_template swg_client_ui_menu swg_client_ui_data swg_shared_utility swg_shared_file
        swg_shared_config swg_shared_diagnostics)
    if(TARGET swg_client_cui_dialogs)
        list(APPEND SWG_W26_05_LIBS swg_client_cui_dialogs)
    endif()
    if(TARGET swg_client_game_commerce)
        list(APPEND SWG_W26_05_LIBS swg_client_game_commerce)
    endif()
    add_executable(w26_05_ticket_interplanetary_test w26_05_ticket_interplanetary_test.cpp)
    target_link_libraries(w26_05_ticket_interplanetary_test PRIVATE ${SWG_W26_05_LIBS})
    target_include_directories(w26_05_ticket_interplanetary_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W26_05_ROOT}/tests/swgCuiTravel ${SWG_W26_05_ROOT}/tests/foundation)
    target_compile_features(w26_05_ticket_interplanetary_test PRIVATE cxx_std_17)
    add_test(NAME w26_05_ticket_interplanetary_test COMMAND w26_05_ticket_interplanetary_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w26_05_ticket_interplanetary_test PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(w26_05_ticket_interplanetary_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
