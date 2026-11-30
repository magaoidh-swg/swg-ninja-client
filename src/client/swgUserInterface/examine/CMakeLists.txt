# swg_client_examine -- the examine screens: SwgCuiExamine (the examine window "WS_Examine"), SwgCuiInventoryInfo (the
# item information pane over ObjectAttributeManager), SwgCuiInventoryEquipment (the paperdoll page), the examine text (ObjectAttributeManager::formatDescription ..)
# and the seams to the neighbouring libraries (ExamineHost).
foreach(dep swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_cui_icons swg_client_cui_managers swg_client_game_datapad swg_client_game_crafting
            swg_client_game_commerce swg_client_game_object swg_shared_network_messages swg_shared_message_dispatch swg_shared_localization swg_shared_object swg_shared_math
            swg_shared_unicode swg_shared_utility swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/examine needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_examine STATIC
    BadgeManager.cpp
    ExamineHost.cpp
    ExamineMessages.cpp
    ExamineSetup.cpp
    ExamineText.cpp
    SwgCuiExamine.cpp
    SwgCuiInventoryEquipment.cpp
    SwgCuiInventoryInfo.cpp)
target_include_directories(swg_client_examine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_examine PUBLIC cxx_std_17)
target_link_libraries(swg_client_examine PUBLIC
    swg_client_game_game_network   # ExamineHost::sendGuildRequest is GameNetwork::send
    swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_cui_icons swg_client_cui_managers swg_client_game_datapad swg_client_game_crafting
    swg_client_game_commerce swg_client_game_object swg_shared_network_messages swg_shared_message_dispatch swg_shared_localization swg_shared_object swg_shared_math
    swg_shared_unicode swg_shared_utility swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_examine)
elseif(MSVC)
    target_compile_options(swg_client_examine PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
