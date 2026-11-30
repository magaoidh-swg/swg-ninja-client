# The frame lock (SWG_REPLAY_FIXED_STEP) and the bloom A/B (--bloom-ab) of the client's offline runs.  ctest -R ^dxv_fl_
#   dxv_fl_unit             the command line (--bloom-ab) and the lock's switch (unset / 0 / 1), no device
get_filename_component(SWG_DXV_FL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_game_core)
    add_executable(dxv_fl_unit_test dxv_fl_unit_test.cpp ${SWG_DXV_FL_ROOT}/src/game/client/application/SwgClient/CommandLine.cpp)
    target_include_directories(dxv_fl_unit_test PRIVATE ${SWG_DXV_FL_ROOT}/src/game/client/application/SwgClient)
    target_link_libraries(dxv_fl_unit_test PRIVATE swg_client_game_core swg_shared_foundation)
    swg_target_warnings(dxv_fl_unit_test)
    add_test(NAME dxv_fl_unit COMMAND dxv_fl_unit_test)
    set_tests_properties(dxv_fl_unit PROPERTIES TIMEOUT 120)
endif()
