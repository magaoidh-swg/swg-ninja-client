# world snapshot and interior layout tests (src/client/game/snapshot).
#   snapshot_unit_test      hand derived expectations on synthetic snapshots / buildout tables, driven through the recording engine (no assets)
# As part of the top-level build: add_subdirectory(tests/snapshot) (after src/client/game/snapshot).
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_game_snapshot)
    message(FATAL_ERROR "tests/snapshot needs swg_client_game_snapshot (src/client/game/snapshot)")
endif()

get_filename_component(SWG_SNAP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

add_executable(snapshot_unit_test snapshot_unit_test.cpp)
target_link_libraries(snapshot_unit_test PRIVATE swg_client_game_snapshot)
target_include_directories(snapshot_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_SNAP_ROOT}/tests/datatable)
target_compile_features(snapshot_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(snapshot_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME snapshot_unit_test COMMAND snapshot_unit_test)
set_tests_properties(snapshot_unit_test PROPERTIES TIMEOUT 300)
