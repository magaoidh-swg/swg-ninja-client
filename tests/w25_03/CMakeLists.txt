# tests: 3D object icons at the wrong size (the draft schematics of the datapad).  Every test name starts with "w25_03_" (ctest -R ^w25_03_).  Part of the test
# build: tests/CMakeLists.txt add_subdirectory.
#   w25_03_datapad_owned_test  SwgCuiDataStorage marks the viewers of the poi and the draft schematics tab as owned by the UI (and no other)
#   w25_03_container_owned_test  SwgCuiInventoryContainer::getViewerForObject: the icon of a container owned by the UI alters its object
get_filename_component(SWG_W25_03_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

# ---- the datapad marks its viewers: the link of tests/swgCuiDatapad's unit test
if(TARGET swg_client_cui_datapad AND TARGET swg_client_game_object_template)
    add_executable(w25_03_datapad_owned_test w25_03_datapad_owned_test.cpp)
    target_link_libraries(w25_03_datapad_owned_test PRIVATE swg_client_cui_datapad swg_client_cui_managers swg_client_game_datapad swg_client_game_object_template)
    target_include_directories(w25_03_datapad_owned_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W25_03_ROOT}/tests/swgCuiDatapad ${SWG_W25_03_ROOT}/tests/foundation)
    target_compile_features(w25_03_datapad_owned_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w25_03_datapad_owned_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w25_03_datapad_owned_test COMMAND w25_03_datapad_owned_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w25_03_datapad_owned_test PROPERTIES TIMEOUT 120)
endif()

# ---- the container's icons: the link of tests/inventory's unit test
if(TARGET swg_client_inventory AND TARGET swg_client_game_object_template)
    add_executable(w25_03_container_owned_test w25_03_container_owned_test.cpp)
    target_link_libraries(w25_03_container_owned_test PRIVATE swg_client_inventory swg_client_game_object_template swg_shared_object swg_shared_utility swg_shared_file swg_shared_config
        swg_shared_diagnostics)
    target_include_directories(w25_03_container_owned_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W25_03_ROOT}/tests/inventory ${SWG_W25_03_ROOT}/tests/foundation)
    target_compile_features(w25_03_container_owned_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w25_03_container_owned_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w25_03_container_owned_test COMMAND w25_03_container_owned_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w25_03_container_owned_test PROPERTIES TIMEOUT 120)
endif()
