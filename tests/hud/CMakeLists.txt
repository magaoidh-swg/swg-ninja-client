# HUD basics and radial menu tests: CuiWorkspace (glass pane, icon), CuiMenuInfoHelper, CuiRadialMenuManager, SwgCuiHud*.
#   hud_unit_test           CuiWorkspace / glass pane / icon with hand-derived expectations (no client install needed)
#   hud_radial_unit_test    CuiMenuInfoHelper and the radial menu cache / request / answer / timeout handling
#   hud_menu_unit_test      populateMenu, menu creation, selection flow, default and double click actions
# As part of the top-level build: add_subdirectory(swgUserInterface/hud) (via src/client) and add_subdirectory(tests/hud).
get_filename_component(SWG_HUD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_hud)
    set(SWG_HUD_TEST_LIBS swg_client_hud swg_shared_object swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    set(SWG_HUD_TEST_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_HUD_ROOT}/tests/foundation ${SWG_HUD_ROOT}/tests/cuiCore ${SWG_HUD_ROOT}/tests/ui)
    foreach(t hud_unit_test hud_radial_unit_test hud_menu_unit_test)
        add_executable(${t} ${t}.cpp)
        target_link_libraries(${t} PRIVATE ${SWG_HUD_TEST_LIBS})
        target_include_directories(${t} PRIVATE ${SWG_HUD_TEST_INCLUDES})
        add_test(NAME ${t} COMMAND ${t})
        set_tests_properties(${t} PROPERTIES TIMEOUT 120)
        if(MSVC)
            target_compile_options(${t} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
        endif()
    endforeach()
endif()
