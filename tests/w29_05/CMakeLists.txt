# Tests of the smaller space UI items; every test name starts with "w29_05_" (ctest -R ^w29_05_)
#   w29_05_radial_ship_test  the ship of a ship control device in the radial menu facts of the production host (RadialMenuHost.cpp): the datapad ship opens its components
#   w29_05_space_ui_test  SwgCuiIMEIndicatorSpace + its registration, the IME indicator name (CuiIMEIndicator), getChassisSlotLongName
# As part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
get_filename_component(SWG_W2905_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_screen_hosts AND TARGET swg_client_game_ship)
    add_executable(w29_05_radial_ship_test w29_05_radial_ship_test.cpp)
    target_link_libraries(w29_05_radial_ship_test PRIVATE swg_client_screen_hosts swg_client_game_ship swg_client_game_object swg_client_game_object_template
        swg_shared_object swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w29_05_radial_ship_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2905_ROOT}/tests/foundation)
    target_compile_definitions(w29_05_radial_ship_test PRIVATE NOMINMAX)
    add_test(NAME w29_05_radial_ship_test COMMAND w29_05_radial_ship_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w29_05_radial_ship_test PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(w29_05_radial_ship_test PRIVATE /W4 /wd4458 /wd4121 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

if(TARGET swg_client_swgcui_misc AND TARGET swg_client_space_radar_group AND TARGET swg_client_cui_ship_management)
    add_executable(w29_05_space_ui_test w29_05_space_ui_test.cpp)
    target_link_libraries(w29_05_space_ui_test PRIVATE swg_client_swgcui_misc swg_client_space_radar_group swg_client_cui_ship_management swg_client_inventory swg_client_cui_icons
        swg_client_game_object swg_client_game_object_template swg_client_ui_menu swg_client_ui_data swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w29_05_space_ui_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2905_ROOT}/tests/foundation ${SWG_W2905_ROOT}/tests/inventory
        ${SWG_W2905_ROOT}/tests/cuiIcons ${SWG_W2905_ROOT}/tests/shipManagement)
    target_compile_definitions(w29_05_space_ui_test PRIVATE NOMINMAX)
    add_test(NAME w29_05_space_ui_test COMMAND w29_05_space_ui_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w29_05_space_ui_test PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(w29_05_space_ui_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
