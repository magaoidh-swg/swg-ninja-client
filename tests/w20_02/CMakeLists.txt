# Tests: skeletal animation completeness -- the authoring side of the animation template types (Iff writers, ui factories, garbageCollect), the
# logical animation table entry writer / list collection, TransformMask::write, BasicSkeletonTemplate::createSkeleton and SkeletalMeshGeneratorTemplate::createAppearance.
# Every test name starts with "w20_02_" (ctest -R ^w20_02_).  Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w20_02_write_unit_test      SYNTHETIC data: every template writer against bytes built by hand (Synth::IffBuilder), skipped children, write(load(write)) through the real
#                               loaders, garbageCollect reach per type (priority blend reaches none), the proxy dropping its target, LAT entries and list collection,
#                               ui factory ownership
#   w20_02_appearance_test      Skeleton creation through BasicSkeletonTemplate::createSkeleton and the mesh generator appearance (SkeletalMeshGeneratorTemplate::createAppearance)
get_filename_component(SWG_W20_02_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_skeletal_appearance OR NOT TARGET swg_client_animation_state_graph OR NOT TARGET swg_client_skeletal_animation_variants)
    message(STATUS "tests/w20_02: the skeletal animation libraries are not configured -- skipped")
    return()
endif()

set(SWG_W20_02_TEST_LIBS swg_client_animation_state_graph swg_client_skeletal_animation_variants swg_client_skeletal_animation)
set(SWG_W20_02_INCLUDES ${SWG_W20_02_ROOT}/tests/skeletalAnimation ${SWG_W20_02_ROOT}/tests/skeletalAnimationVariants)

# ---- synthetic data ----------------------------------------------------------------------------------------------------------------------------------
add_executable(w20_02_write_unit_test w20_02_write_unit_test.cpp)
target_link_libraries(w20_02_write_unit_test PRIVATE ${SWG_W20_02_TEST_LIBS})
target_include_directories(w20_02_write_unit_test PRIVATE ${SWG_W20_02_INCLUDES})
target_compile_features(w20_02_write_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w20_02_write_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w20_02_write_unit_test COMMAND w20_02_write_unit_test)

# ---- the bindings that need the skeletal appearance library ---------------------------------------------------------------------------------------------
add_executable(w20_02_appearance_test w20_02_appearance_test.cpp)
target_link_libraries(w20_02_appearance_test PRIVATE swg_client_skeletal_appearance)
target_include_directories(w20_02_appearance_test PRIVATE ${SWG_W20_02_ROOT}/tests/skeletalAnimation ${SWG_W20_02_ROOT}/tests/skeletalAnimationMesh)
target_compile_features(w20_02_appearance_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w20_02_appearance_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w20_02_appearance_test COMMAND w20_02_appearance_test)
set_tests_properties(w20_02_appearance_test PROPERTIES TIMEOUT 300)
