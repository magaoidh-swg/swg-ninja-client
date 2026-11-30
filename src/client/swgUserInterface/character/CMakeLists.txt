# swg_client_cui_character -- the character sheet and skills screens: SwgCuiCharacterSheet, SwgCuiSkills2 with its
# pages SwgCuiSkills2Profession / MyStats / ProfessionList / ProfessionGraph, CuiDeleteSkillConfirmation and the experience monitor SwgCuiExpMonitor / SwgCuiExpMonitorBox.
#
# Integration: add_subdirectory(src/client/swgUserInterface/character) in the top-level CMakeLists.txt after src/client/cuiGame/managers; add_subdirectory(swgCuiCharacter)
# in tests/CMakeLists.txt.  Widgets this library does not link (UIComboBox, UITable, UITreeView) and the game objects are reached through SwgCuiCharacterHost.
foreach(dep swg_client_cui_managers swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/character needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_character STATIC
    CuiDeleteSkillConfirmation.cpp
    SwgCuiCharacterHost.cpp
    SwgCuiCharacterMessages.cpp
    SwgCuiCharacterSetup.cpp
    SwgCuiCharacterSheet.cpp
    SwgCuiStatMigration.cpp
    CuiCreatureAttributeTable.cpp
    SwgCuiCharacterStringIds.cpp
    SwgCuiCharacterTable.cpp
    SwgCuiExpMonitor.cpp
    SwgCuiExpMonitorBox.cpp
    SwgCuiSkills2.cpp
    SwgCuiSkills2MyStats.cpp
    SwgCuiSkills2Profession.cpp
    SwgCuiSkills2ProfessionGraph.cpp
    SwgCuiSkills2ProfessionList.cpp)
target_include_directories(swg_client_cui_character PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_character PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_character PUBLIC swg_client_cui_managers swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu
    swg_shared_message_dispatch swg_shared_network_messages swg_shared_skill_system swg_shared_localization swg_shared_unicode swg_shared_utility swg_shared_diagnostics swg_shared_debug)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_character)
elseif(MSVC)
    target_compile_options(swg_client_cui_character PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
