# World overlay tests: CuiObjectTextManager, CuiChatBubbleManager + BubbleStack, CuiSocialsManager,
# CuiSocialsParser, CuiAnimationManager, CuiConsent, CuiUtils and the StringId tables.  Built from
# the top level (SWG_BUILD_TESTS).  Every test name starts with "cuioverlays" (ctest regex 'cuioverlays').
#
# cuioverlays_unit_test : behaviour with known answers, on synthetic objects through a fake CuiOverlayHost.
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_COV_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
# TestHarness.h (the CHECK macros) lives in tests/localization/lowimage
set(SWG_LOWIMAGE_SRC "${SWG_COV_ROOT}/tests/localization/lowimage")

add_executable(cuioverlays_unit_test cuioverlays_unit_test.cpp)
target_link_libraries(cuioverlays_unit_test PRIVATE swg_client_cui_overlays)
target_include_directories(cuioverlays_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_LOWIMAGE_SRC})
target_compile_options(cuioverlays_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
add_test(NAME cuioverlays_unit_test COMMAND cuioverlays_unit_test)
set_tests_properties(cuioverlays_unit_test PROPERTIES TIMEOUT 120)
