# Tests of entering buildings: the cell permission.  Every test name starts with "w13_01_" (ctest -R w13_01_).  Part of the
# top-level build: add_subdirectory(tests/w13_01) (after tests/w12_04).
#   w13_01_cell_permission_test  UpdateCellPermissionMessage reaches the cell object through the GroundScene seam (no install)
get_filename_component(SWG_W13_01_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_game_network)
    message(STATUS "tests/w13_01: swg_client_game_network not configured -- skipped")
    return()
endif()

add_executable(w13_01_cell_permission_test w13_01_cell_permission_test.cpp)
target_link_libraries(w13_01_cell_permission_test PRIVATE swg_client_game_network swg_shared_network_messages swg_shared_object swg_shared_config)
target_include_directories(w13_01_cell_permission_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W13_01_ROOT}/tests/foundation)
target_compile_definitions(w13_01_cell_permission_test PRIVATE NOMINMAX)
target_compile_features(w13_01_cell_permission_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w13_01_cell_permission_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w13_01_cell_permission_test COMMAND w13_01_cell_permission_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w13_01_cell_permission_test PROPERTIES TIMEOUT 120)
