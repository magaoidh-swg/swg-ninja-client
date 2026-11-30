# Game menu / window key routes.  Every test name starts with "w11_03_" (ctest -R w11_03_).
#   w11_03_game_menu_keys_test   the router routes gameMenuActivate / the window keys / the key pairs through the CuiActionManager; the SwgCuiGameMenu buttons
#                                Resume / Exit / Logout
# As part of the top-level build: add_subdirectory(tests/gameMenuKeys) (after tests/groundHud).
get_filename_component(SWG_W11_03_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_ground_hud_bindings)
    add_executable(w11_03_game_menu_keys_test w11_03_game_menu_keys_test.cpp)
    target_link_libraries(w11_03_game_menu_keys_test PRIVATE swg_client_ground_hud_bindings swg_shared_localization swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w11_03_game_menu_keys_test PRIVATE ${SWG_W11_03_ROOT}/tests/foundation ${SWG_W11_03_ROOT}/tests/cuiCore)
    add_test(NAME w11_03_game_menu_keys_test COMMAND w11_03_game_menu_keys_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w11_03_game_menu_keys_test PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(w11_03_game_menu_keys_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
