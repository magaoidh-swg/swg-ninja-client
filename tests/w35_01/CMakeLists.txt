# The per-object alter work that leads crowded frames ([ClientImprovements] fastObjectWork).  Every test is named w35_01_* (ctest -R ^w35_01_).
#
#   w35_01_object_work_test     in-process: RenderWorld::transformToDpvsMatrix off / on / on with the verification for 40,000 transforms of random and special floats
#                               (identical matrices and Fatal texts); TerrainObject::getHeightReusing against getHeight from the same state of one naboo terrain world (the
#                               install's terrain/naboo.trn; level of detail passes, 48 creatures, other callers, a precision change): identical answers and terrain
#                               object cache states, the records reused and recomputed; the reuser answers for the newest appearance only.  The terrain part is
#                               skipped without the install (the matrix part still runs).
get_filename_component(SWG_W35_01_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
get_filename_component(SWG_W35_01_CLIENT_DIR "${SWG_CLIENT_DIR}" ABSOLUTE)

if(TARGET swg_client_terrain_appearance AND TARGET swg_client_render_world AND TARGET swg_shared_fast_alters)
    add_executable(w35_01_object_work_test w35_01_object_work_test.cpp)
    target_link_libraries(w35_01_object_work_test PRIVATE swg_client_terrain_appearance swg_client_render_world swg_shared_fast_alters swg_shared_file swg_shared_config)
    target_include_directories(w35_01_object_work_test PRIVATE ${SWG_W35_01_ROOT}/tests/foundation ${SWG_W35_01_ROOT}/src/client/terrain)
    target_compile_definitions(w35_01_object_work_test PRIVATE SWG_DEFAULT_CLIENT_DIR="${SWG_W35_01_CLIENT_DIR}")
    target_compile_features(w35_01_object_work_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w35_01_object_work_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w35_01_object_work_test COMMAND w35_01_object_work_test)
    set_tests_properties(w35_01_object_work_test PROPERTIES TIMEOUT 900)
endif()
