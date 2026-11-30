# Tests of the skeletal appearance (src/client/skeletalAnimation/appearance).  Part of the top-level build (add_subdirectory(tests/skeletalAppearance)).
#
# Tests
#   appearance_unit_test    LodDistanceTable, SkeletalAppearanceTemplate (0001/0002/0003, errors, tools interface, write), Skeleton (segments, hardpoints, pose, scale, modifiers,
#                           extent), SkeletalAppearance2 (attachments, wearables, lod selection, planned lods, fade), CharacterLodManager on SYNTHETIC files; the expectations
#                           are derived by hand
get_filename_component(SWG_APP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_executable(appearance_unit_test appearance_unit_test.cpp)
target_link_libraries(appearance_unit_test PRIVATE swg_client_skeletal_appearance)
target_include_directories(appearance_unit_test PRIVATE ${SWG_APP_ROOT}/tests/skeletalAnimation)
if(MSVC)
    target_compile_options(appearance_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    target_link_options(appearance_unit_test PRIVATE /MAP)
endif()
add_test(NAME appearance_unit_test COMMAND appearance_unit_test)
set_tests_properties(appearance_unit_test PROPERTIES TIMEOUT 300)
