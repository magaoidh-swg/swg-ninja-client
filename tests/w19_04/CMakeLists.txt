# Tests of the social consent and the chat senders: CuiConsentManager and the consent windows, the group invitation window, the chat window's remaining senders
# ChatStartInput / DebugPrintUi / WhoStatusMessage, and the root window's CommandParserRequest receiver.  Every test name starts with
# "w19_04_" (ctest -R ^w19_04_).  Part of the test build: tests/CMakeLists.txt add_subdirectory.
#   w19_04_consent_test          CuiConsentManager (ids, placements, answers, dismissals) over real CuiConsent windows in a recording workspace and in the real CuiWorkspace; the server's
#                                ConsentRequestMessage (bytes in the original's archive layout) and the HUD action "askconsent" through the chained hooks; the response sent to the server
#   w19_04_group_consent_test    Core3's group invitation (CREO 6 update 7) -> GroupManager -> the real consent window: Yes / No / X / a second invitation / /join / /decline
#   w19_04_chat_senders_test     ChatStartInput (the HUD hook), DebugPrintUi, WhoStatusMessage from Core3's PLAY 3 player bitmasks, and the CommandParserRequest receiver of the
#                                root window, through the production bindings of the chat window and the HUD
get_filename_component(SWG_W19_04_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET SwgClient OR NOT TARGET swg_client_screen_hosts)
    message(STATUS "tests/w19_04: SwgClient / swg_client_screen_hosts not configured -- skipped")
    return()
endif()

# the link recipe of tests/w18_02: the screen hosts' libraries first, then the executable's own libraries, with the application's ClientGameHosts.cpp compiled in (it
# fixes which copy of sharedFile satisfies the Iff symbols)
set(SWG_W19_04_LIBS swg_client_screen_hosts swg_client_game_player swg_client_game_command swg_client_game_object swg_client_game_object_template swg_client_game_ship
    swg_client_cui_managers swg_client_cui_settings swg_client_cui_combat swg_client_cui_chat swg_client_cui_community swg_client_swgcui_core
    swg_shared_network_messages swg_shared_network_messages_commerce swg_shared_game_data swg_shared_game_packaging swg_shared_localization swg_shared_utility swg_shared_file
    swg_shared_config swg_shared_diagnostics swg_shared_object swg_shared_container swg_shared_foundation)
foreach(extra swg_client_ground_hud_bindings swg_client_cui_chat_screens_bindings)
    if(TARGET ${extra})
        list(APPEND SWG_W19_04_LIBS ${extra})
    endif()
endforeach()
set(SWG_W19_04_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W19_04_ROOT}/tests/w18_02 ${SWG_W19_04_ROOT}/tests/w17_03 ${SWG_W19_04_ROOT}/tests/w18_01 ${SWG_W19_04_ROOT}/tests/chatSystem
    ${SWG_W19_04_ROOT}/tests/hudGroundChat ${SWG_W19_04_ROOT}/tests/groundHud ${SWG_W19_04_ROOT}/tests/cuiOverlays ${SWG_W19_04_ROOT}/tests/foundation ${SWG_W19_04_ROOT}/tests/common
    ${SWG_W19_04_ROOT}/src/client/cuiGame/hosts ${SWG_W19_04_ROOT}/src/client/swgUserInterface/core ${SWG_W19_04_ROOT}/src/game/client/application/SwgClient)

function(swg_w19_04_test name)
    add_executable(${name} ${name}.cpp ${SWG_W19_04_ROOT}/src/game/client/application/SwgClient/ClientGameHosts.cpp)
    target_link_libraries(${name} PRIVATE ${SWG_W19_04_LIBS} $<TARGET_PROPERTY:SwgClient,LINK_LIBRARIES>)
    target_include_directories(${name} PRIVATE ${SWG_W19_04_INCLUDES})
    target_compile_definitions(${name} PRIVATE NOMINMAX)
    target_compile_features(${name} PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /wd4458 /wd4121 /D_CRT_SECURE_NO_WARNINGS /utf-8)
        target_link_options(${name} PRIVATE /DEBUG)   # a pdb in Release: CrashTrace names the function of an access violation
    endif()
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(${name} PROPERTIES TIMEOUT 300)
endfunction()

swg_w19_04_test(w19_04_consent_test)
swg_w19_04_test(w19_04_group_consent_test)
swg_w19_04_test(w19_04_chat_senders_test)
