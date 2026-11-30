# Tests of the fast mesh collision ([ClientImprovements] fastCollision).  One ctest regex selects them all:  ^w35_02_
#   w35_02_tree_test               the fast mesh collision (collideAccelerated with the TriangleCandidateTree) against the v1.0 loops on synthetic meshes made to be
#                                  hard for a bounding volume reject (slivers, degenerate triangles, flat hull panels with shared edges, far, tiny and huge meshes) and
#                                  segments of many kinds (glow lines of sight ending on / near the surface, grazing, through corners, non-finite), at 24 and 53 bit
#                                  precision: identical bool and CollisionInfo bytes; every triangle that hits on its own is a candidate of the tree
if(TARGET swg_client_shader_primitive_set AND TARGET swg_shared_fast_collision)
    add_executable(w35_02_tree_test w35_02_tree_test.cpp)
    target_link_libraries(w35_02_tree_test PRIVATE swg_client_shader_primitive_set swg_shared_fast_collision swg_shared_collision swg_shared_math)
    target_compile_definitions(w35_02_tree_test PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
    swg_target_warnings(w35_02_tree_test)
    add_test(NAME w35_02_tree_test COMMAND w35_02_tree_test)
    set_tests_properties(w35_02_tree_test PROPERTIES TIMEOUT 600)
endif()
