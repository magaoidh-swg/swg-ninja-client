# datapad / planet map / waypoint monitor / locations / quest journal tests
#   swgcui_datapad_unit_test    hand-derived expectations on pages built from text (the widgets other libraries own are stand-ins), a recording SwgCuiDatapadHost
# As part of the top-level build: add_subdirectory(swgCuiDatapad) in tests/CMakeLists.txt.
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_DPUI_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_cui_datapad)
    add_executable(swgcui_datapad_unit_test swgcui_datapad_unit_test.cpp)
    target_link_libraries(swgcui_datapad_unit_test PRIVATE swg_client_cui_datapad swg_client_cui_managers swg_client_game_datapad swg_client_game_object_template)
    target_include_directories(swgcui_datapad_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_DPUI_ROOT}/tests/cuiNetworkManagers ${SWG_DPUI_ROOT}/tests/datatable
                               ${SWG_DPUI_ROOT}/tests/foundation ${SWG_DPUI_ROOT}/tests/gameData)
    target_compile_options(swgcui_datapad_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    add_test(NAME swgcui_datapad_unit_test COMMAND swgcui_datapad_unit_test)
    set_tests_properties(swgcui_datapad_unit_test PROPERTIES TIMEOUT 120)
endif()
