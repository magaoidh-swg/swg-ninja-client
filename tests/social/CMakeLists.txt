# Mail, group and group loot tests.  Every test name starts with "w8_12_" (ctest -R).
#   w8_12_mail_test         SocialMailText, MailAttachmentList, SwgCuiPersistentMessageBrowser and SwgCuiPersistentMessageComposer on real UI trees and the real mail manager
#   w8_12_group_test        SwgCuiGroup on a real UI tree, real GroupObject baselines and real SwgCuiStatusGround panels
#   w8_12_lottery_test      SwgCuiGroupLootLottery + ContainerFilter / IconCallback over a real SwgCuiContainerProviderDefault and a fake container viewer
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W812_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET swg_client_cui_social)
    message(FATAL_ERROR "tests/social needs swg_client_cui_social (add_subdirectory(src/client/swgUserInterface/social) first)")
endif()

function(swg_w812_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE swg_client_cui_social swg_client_game_object swg_client_game_object_template swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W812_ROOT}/tests/cuiNetworkManagers ${SWG_W812_ROOT}/tests/datatable
                                               ${SWG_W812_ROOT}/tests/gameData)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endfunction()

swg_w812_test(w8_12_mail_test)
swg_w812_test(w8_12_group_test)
swg_w812_test(w8_12_lottery_test)
