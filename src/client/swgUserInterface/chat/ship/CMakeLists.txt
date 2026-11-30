# swg_client_cui_ship_parsers -- the "/ship" command parser SwgCuiCommandParserShip (performParsing) and its
# "WeaponGroup" sub parser SwgCuiCommandParserShipWeaponGroup.
# Integration (top level): add_subdirectory(src/client/swgUserInterface/chat/ship) after src/client/swgUserInterface/chat, game/ship, game/spaceManagers, game/spaceControl and
# before src/client/swgUserInterface/space; SwgCuiShipManagementSetup::installHooks adds the parser to the sub parsers of SwgCuiCommandParserDefault.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_command_parser swg_client_game_object swg_client_game_ship swg_client_game_space_managers swg_client_game_spaceControl swg_client_game_core
            swg_client_userinterface swg_shared_game_ship swg_shared_random swg_shared_object swg_shared_unicode swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/chat/ship needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_ship_parsers STATIC
    SwgCuiCommandParserShip.cpp
    SwgCuiCommandParserShipWeaponGroup.cpp)
target_include_directories(swg_client_cui_ship_parsers PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_ship_parsers PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_ship_parsers PUBLIC
    swg_shared_command_parser swg_client_game_object swg_client_game_ship swg_client_game_space_managers swg_client_game_spaceControl swg_client_game_core
    swg_client_userinterface swg_shared_game_ship swg_shared_random swg_shared_object swg_shared_unicode swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_ship_parsers)
elseif(MSVC)
    target_compile_options(swg_client_cui_ship_parsers PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
