# tests/sharedLibraries -- the shared libraries on x64.  Every test name starts with "w64b_04_" (ctest -R ^w64b_04_); the tests run in the x86 and the x64 tree.
#   w64b_04_pathsearch_unit_test        PathSearch on generated graphs against a Dijkstra reference: optimal cost, edges, clean marks, repeatable
if(TARGET swg_shared_pathfinding)
    add_executable(w64b_04_pathsearch_unit_test w64b_04_pathsearch_unit_test.cpp)
    target_link_libraries(w64b_04_pathsearch_unit_test PRIVATE swg_shared_pathfinding swg_shared_collision_floor swg_shared_file swg_shared_config swg_shared_foundation)
    if(MSVC)
        target_compile_options(w64b_04_pathsearch_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
        target_compile_definitions(w64b_04_pathsearch_unit_test PRIVATE NOMINMAX)
    endif()
    add_test(NAME w64b_04_pathsearch_unit_test COMMAND w64b_04_pathsearch_unit_test)
    set_tests_properties(w64b_04_pathsearch_unit_test PROPERTIES TIMEOUT 300)
endif()
