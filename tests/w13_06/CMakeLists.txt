# Tests (visible shadows).  Every test name starts with "w13_06_" (ctest -R w13_06_).  Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w13_06_shadow_seams_test  the ClientObjectHost seams of the skeletal ShadowVolume as bound by SetupClientObjectSpecial, ShadowManager::updateShadows
get_filename_component(SWG_W13_06_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_object_special OR NOT TARGET swg_client_object)
    message(STATUS "tests/w13_06: swg_client_object_special not configured -- skipped")
    return()
endif()

add_executable(w13_06_shadow_seams_test w13_06_shadow_seams_test.cpp)
target_link_libraries(w13_06_shadow_seams_test PRIVATE swg_client_object_special swg_client_object swg_shared_diagnostics)
target_include_directories(w13_06_shadow_seams_test PRIVATE ${SWG_W13_06_ROOT}/tests/foundation)
target_compile_features(w13_06_shadow_seams_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w13_06_shadow_seams_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w13_06_shadow_seams_test COMMAND w13_06_shadow_seams_test)
set_tests_properties(w13_06_shadow_seams_test PROPERTIES TIMEOUT 300)
