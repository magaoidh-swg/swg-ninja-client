# ClientDataFile (.cdf) tests.
#   client_data_file_unit_test     loading on synthetic .cdf files with recording asset fakes (no client install, no object runtime)
# Not written yet: a test that executes ClientDataFile::apply / applyOnOff / applyDamage / applyGlows / the vehicle thrusters.
cmake_minimum_required(VERSION 3.16)
if(NOT TARGET swg_client_game_client_data_file)
    message(STATUS "tests/clientDataFile: swg_client_game_client_data_file not configured -- skipped")
    return()
endif()

get_filename_component(SWG_CDF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_library(cdf_test_support STATIC CdfTestSupport.cpp)
target_link_libraries(cdf_test_support PUBLIC swg_client_game_client_data_file)
target_include_directories(cdf_test_support PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CDF_ROOT}/tests/foundation)
target_compile_features(cdf_test_support PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(cdf_test_support PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

function(swg_cdf_test target)
    add_executable(${target} ${ARGN})
    target_link_libraries(${target} PRIVATE cdf_test_support)
    target_compile_features(${target} PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endfunction()

swg_cdf_test(client_data_file_unit_test client_data_file_unit_test.cpp)
add_test(NAME client_data_file_unit_test COMMAND client_data_file_unit_test)
set_tests_properties(client_data_file_unit_test PROPERTIES TIMEOUT 300)
