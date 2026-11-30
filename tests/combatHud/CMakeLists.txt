# Combat HUD tests: SwgCuiNetStatus / SwgCuiIncap / SwgCuiSystemMessage / SwgCuiTargets / SwgCuiAllTargets /
# SwgCuiCombatQueue and the network throughput sample.
#   combathud_unit_test         behaviour with hand-derived expectations
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/combatHud) and add_subdirectory(tests/combatHud).
# CombatHudTestSupport.h is a helper header that other test directories include.
get_filename_component(SWG_COMBATHUD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_combat_hud)
    set(SWG_COMBATHUD_TEST_LIBS swg_client_combat_hud swg_shared_object swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    set(SWG_COMBATHUD_TEST_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_COMBATHUD_ROOT}/tests/foundation)

    add_executable(combathud_unit_test combathud_unit_test.cpp)
    target_link_libraries(combathud_unit_test PRIVATE ${SWG_COMBATHUD_TEST_LIBS})
    target_include_directories(combathud_unit_test PRIVATE ${SWG_COMBATHUD_TEST_INCLUDES})
    add_test(NAME combathud_unit_test COMMAND combathud_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(combathud_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(combathud_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
