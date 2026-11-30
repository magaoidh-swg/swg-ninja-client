# Ship management screen tests; every test name starts with "w23_04_" (ctest -R ^w23_04_)
#   w23_04_ship_unit_test          constants (the 58 StringIds, window names, ranges), the "/ship" command parser with its "WeaponGroup" sub parser, the default host, SwgCuiShipChoose and
#                                  SwgCuiWeaponGroupAssignment on synthetic pages (the real UIComposite / UIList / UIButton / UIText widgets), the registration and the hooks;
#                                  the expectations are derived by hand (no client install needed)
#   w23_04_ship_host_test          the production bindings (ShipScreenHost.cpp): the parking message 0x41D as SwgCuiShipChoose::ShipParkingDataReceived, the profile path of the weapon
#                                  groups, the [ClientGame] validateShipParkingLocation key
# As part of the top-level build: add_subdirectory(shipManagement) in tests/CMakeLists.txt (after droidCommand).
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W2304_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET swg_client_cui_ship_management)
    message(FATAL_ERROR "tests/shipManagement needs swg_client_cui_ship_management (add_subdirectory(src/client/swgUserInterface/space) first)")
endif()

set(SWG_W2304_LIBS swg_client_cui_ship_management swg_client_cui_ship_parsers swg_client_game_object swg_client_game_object_template swg_shared_utility swg_shared_file swg_shared_config
    swg_shared_diagnostics)

function(swg_w2304_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE ${SWG_W2304_LIBS})
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2304_ROOT}/tests/foundation)
    target_compile_definitions(${name} PRIVATE NOMINMAX)
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(${name} PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endfunction()

swg_w2304_test(w23_04_ship_unit_test)

# the production host (src/client/cuiGame/hosts/ShipScreenHost.cpp)
if(TARGET swg_client_screen_hosts)
    add_executable(w23_04_ship_host_test w23_04_ship_host_test.cpp)
    target_link_libraries(w23_04_ship_host_test PRIVATE swg_client_screen_hosts ${SWG_W2304_LIBS} swg_client_game_space_managers swg_client_game_player swg_shared_object
                                                        swg_shared_localization swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w23_04_ship_host_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2304_ROOT}/tests/foundation ${SWG_W2304_ROOT}/tests/common ${SWG_W2304_ROOT}/tests/clientGraphics)
    target_compile_definitions(w23_04_ship_host_test PRIVATE NOMINMAX)
    add_test(NAME w23_04_ship_host_test COMMAND w23_04_ship_host_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w23_04_ship_host_test PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(w23_04_ship_host_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
