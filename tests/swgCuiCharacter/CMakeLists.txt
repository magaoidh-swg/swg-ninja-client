# character sheet / skills / experience monitor tests
#   swgcui_character_unit_test  hand-derived expectations on pages built from text (the widgets other libraries own are stand-ins), in-memory string tables and skill data
# As part of the top-level build: add_subdirectory(swgCuiCharacter) in tests/CMakeLists.txt.
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_CHAR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_cui_character)
    add_executable(swgcui_character_unit_test swgcui_character_unit_test.cpp)
    target_link_libraries(swgcui_character_unit_test PRIVATE swg_client_cui_character swg_client_cui_managers)
    target_include_directories(swgcui_character_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CHAR_ROOT}/tests/cuiNetworkManagers ${SWG_CHAR_ROOT}/tests/datatable
                               ${SWG_CHAR_ROOT}/tests/gameData)
    target_compile_options(swgcui_character_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    add_test(NAME swgcui_character_unit_test COMMAND swgcui_character_unit_test)
    set_tests_properties(swgcui_character_unit_test PROPERTIES TIMEOUT 120)
endif()
