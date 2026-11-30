# Tests of the production hosts of the game screens; every test name starts with "w10i_03_" (ctest regex w10i_03_)
#   w10i_03_hosts_unit_test    GameObjectTypeNames, RadialMenuRanges, ClientScreenHosts::installAll / removeAll (the host-is-default probe) and the production hosts of the inventory,
#                              chat window, world overlays, alarm clock, trade, craft manager, mission, dialogs, datapad, social, auction and community screens over a scripted game
#                              world (a NetworkScene with a player, client objects in containers, the recording command queue, the system message manager); the expectations are
#                              derived by hand (no client install needed)
#   w10i_03_misc_unit_test     SwgCuiNews and SwgCuiIMEIndicator on pages built from text, and their registrations (SwgCuiMiscSetup)
#   w10i_03_mediators_unit_test the registrations of SwgCuiMediatorFactorySetup::install: 90 bound, the 4 pending ones are the screens that have no class
#                              (IMEInput, DebugInfoPage, BugSubmission, VehicleProto)
# As part of the top-level build: add_subdirectory(src/client/cuiGame/hosts) and add_subdirectory(tests/screenHosts).
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W10I03_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET swg_client_screen_hosts)
    message(FATAL_ERROR "tests/screenHosts needs swg_client_screen_hosts (add_subdirectory(src/client/cuiGame/hosts) first)")
endif()

set(SWG_W10I03_LIBS swg_client_screen_hosts swg_client_swgcui_resource swg_client_game_object swg_client_game_object_template swg_client_ui_menu swg_client_ui_data
    swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)

add_executable(w10i_03_hosts_unit_test w10i_03_hosts_unit_test.cpp)
target_link_libraries(w10i_03_hosts_unit_test PRIVATE ${SWG_W10I03_LIBS})
target_include_directories(w10i_03_hosts_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W10I03_ROOT}/tests/foundation ${SWG_W10I03_ROOT}/tests/common
    ${SWG_W10I03_ROOT}/tests/clientGraphics ${SWG_W10I03_ROOT}/tests/swgCuiResource)
target_compile_definitions(w10i_03_hosts_unit_test PRIVATE NOMINMAX)
add_test(NAME w10i_03_hosts_unit_test COMMAND w10i_03_hosts_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w10i_03_hosts_unit_test PROPERTIES TIMEOUT 180)
if(MSVC)
    target_compile_options(w10i_03_hosts_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# the registrations of SwgCuiMediatorFactorySetup::install: only the screens without a class stay pending
if(TARGET swg_client_swgcui_core)
    add_executable(w10i_03_mediators_unit_test w10i_03_mediators_unit_test.cpp)
    target_link_libraries(w10i_03_mediators_unit_test PRIVATE swg_client_swgcui_core swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w10i_03_mediators_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W10I03_ROOT}/tests/foundation ${SWG_W10I03_ROOT}/tests/cuiCore)
    add_test(NAME w10i_03_mediators_unit_test COMMAND w10i_03_mediators_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w10i_03_mediators_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w10i_03_mediators_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

# SwgCuiNews and SwgCuiIMEIndicator
if(TARGET swg_client_swgcui_misc)
    add_executable(w10i_03_misc_unit_test w10i_03_misc_unit_test.cpp)
    target_link_libraries(w10i_03_misc_unit_test PRIVATE swg_client_swgcui_misc swg_client_inventory swg_client_cui_icons swg_client_game_object swg_client_game_object_template swg_client_ui_menu
        swg_client_ui_data swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w10i_03_misc_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W10I03_ROOT}/tests/foundation ${SWG_W10I03_ROOT}/tests/inventory ${SWG_W10I03_ROOT}/tests/cuiIcons)
    target_compile_definitions(w10i_03_misc_unit_test PRIVATE NOMINMAX)
    add_test(NAME w10i_03_misc_unit_test COMMAND w10i_03_misc_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w10i_03_misc_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w10i_03_misc_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
