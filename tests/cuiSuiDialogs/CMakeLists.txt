# Tests of the data driven dialogs (CuiDataDrivenPageManager / CuiDataDrivenPage, the generic dialogs, CuiConversationMenu); every test name starts with
# "cuisuidialogs":
#   cuisuidialogs_unit_test   behaviour with hand-derived expectations on pages built from text, recording hosts for the neighbours (no assets)
# As part of the top-level build: add_subdirectory(src/client/cuiGame/sui), add_subdirectory(src/client/cuiGame/dialogs) and add_subdirectory(cuiSuiDialogs) in tests/CMakeLists.txt.
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_SUID_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_cui_sui AND TARGET swg_client_cui_dialogs)
    add_executable(cuisuidialogs_unit_test cuisuidialogs_unit_test.cpp)
    target_link_libraries(cuisuidialogs_unit_test PRIVATE swg_client_cui_sui swg_client_cui_dialogs swg_client_cui_managers swg_client_game_object_template swg_shared_config swg_shared_file)
    target_include_directories(cuisuidialogs_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_SUID_ROOT}/tests/cuiNetworkManagers ${SWG_SUID_ROOT}/tests/datatable
                               ${SWG_SUID_ROOT}/tests/gameData ${SWG_SUID_ROOT}/tests/localization/lowimage)
    target_compile_options(cuisuidialogs_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    add_test(NAME cuisuidialogs_unit_test COMMAND cuisuidialogs_unit_test)
    set_tests_properties(cuisuidialogs_unit_test PROPERTIES TIMEOUT 180)
endif()
