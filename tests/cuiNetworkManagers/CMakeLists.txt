# Network facing CUI managers tests: CuiSystemMessageManager, CuiPoiManager, CuiSkillManager, CuiConversationManager,
# CuiPersistentMessageManager ....  Built from the top level (SWG_BUILD_TESTS), like the other tests that need the whole tree.
#
# cuinetworkmanagers_unit_test : behaviour with known answers, on synthetic messages, skill tables and string tables.
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_CNM_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_executable(cuinetworkmanagers_unit_test cuinetworkmanagers_unit_test.cpp unit_system.cpp unit_skill.cpp unit_conversation.cpp unit_mail.cpp unit_inventory.cpp)
target_link_libraries(cuinetworkmanagers_unit_test PRIVATE swg_client_cui_managers)
target_include_directories(cuinetworkmanagers_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CNM_ROOT}/tests/datatable ${SWG_CNM_ROOT}/tests/gameData)
target_compile_options(cuinetworkmanagers_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
add_test(NAME cuinetworkmanagers_unit_test COMMAND cuinetworkmanagers_unit_test)
set_tests_properties(cuinetworkmanagers_unit_test PROPERTIES TIMEOUT 120)
