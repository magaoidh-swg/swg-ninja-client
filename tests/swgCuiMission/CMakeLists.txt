# mission terminal tests
#   swgcui_mission_unit_test  hand-derived expectations on pages built from text (the real UITable / UITabbedPane / UIButton / UIText), synthetic mission objects (baseline bytes
#                             written from the constructor), in-memory string tables and a recording CuiMissionHost
# As part of the top-level build: add_subdirectory(swgCuiMission) in tests/CMakeLists.txt.
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_MISSION_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_cui_mission)
    add_executable(swgcui_mission_unit_test swgcui_mission_unit_test.cpp)
    target_link_libraries(swgcui_mission_unit_test PRIVATE swg_client_cui_mission swg_client_game_object_social swg_client_game_object_template swg_shared_network_messages)
    target_include_directories(swgcui_mission_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_MISSION_ROOT}/tests/foundation)
    target_compile_options(swgcui_mission_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    add_test(NAME swgcui_mission_unit_test COMMAND swgcui_mission_unit_test)
    set_tests_properties(swgcui_mission_unit_test PROPERTIES TIMEOUT 120)
endif()
