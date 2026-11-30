# Tests of start-up install steps: PooledString, LocationManager, the ObjectTemplate crash text step of SetupSharedObject::install,
# the [ClientObject] screenShader string option and the TextureList cleanup callback helper.  One regex selects them: ctest -R "^w30_03_".
#   w30_03_unit_test   asset free behaviour tests (expectations derived by hand)
# As part of the top-level build: add_subdirectory(tests/w30_03) from tests/CMakeLists.txt.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_utility swg_shared_object swg_shared_object_template swg_shared_crash_report swg_client_object swg_client_graphics_core)
    if(NOT TARGET ${dep})
        message(STATUS "tests/w30_03: ${dep} is not configured -- skipped")
        return()
    endif()
endforeach()

add_executable(w30_03_unit_test w30_03_unit_test.cpp)
target_link_libraries(w30_03_unit_test PRIVATE swg_client_object swg_client_graphics_core swg_shared_object swg_shared_object_template swg_shared_utility swg_shared_crash_report
    swg_shared_config swg_shared_foundation_core swg_shared_foundation)
target_compile_features(w30_03_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w30_03_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /utf-8)
endif()
add_test(NAME w30_03_unit_test COMMAND w30_03_unit_test)
set_tests_properties(w30_03_unit_test PROPERTIES TIMEOUT 120)
