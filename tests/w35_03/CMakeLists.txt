# Tests of the work of a ground scene's loading ([ClientImprovements] fastGroundLoad).  Every test name starts with "w35_03_" (ctest -R ^w35_03_).  Part of
# the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w35_03_work_unit_test          in-process: the shared workers (GroundLoadWork::parallelFor: every item once, nested jobs, two threads, exceptions; the caller's
#                                  x87 control word and SSE register on the workers for 15 combinations) and CollisionBuckets::build off / on on synthetic meshes at
#                                  24 and 53 bit precision (the same buckets, boxes and indices; small meshes stay on the v1.0 loop; a bad index throws on both)
if(TARGET swg_shared_ground_load_work AND TARGET swg_shared_collision)
    add_executable(w35_03_work_unit_test w35_03_work_unit_test.cpp)
    target_link_libraries(w35_03_work_unit_test PRIVATE swg_shared_ground_load_work swg_shared_collision)
    target_compile_features(w35_03_work_unit_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w35_03_work_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w35_03_work_unit_test COMMAND w35_03_work_unit_test)
    set_tests_properties(w35_03_work_unit_test PROPERTIES TIMEOUT 300)
endif()
