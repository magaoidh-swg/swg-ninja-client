# clientObject special appearance / object / shadow tests.  Part of the top level build.
#   object_special_unit_test  ShadowManager, ShadowVolume, ShadowBlobManager, ObjectListCamera, the wind controllers and GlowAppearance against expectations computed by
#                              hand or by an independent brute force oracle (no game data needed)
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_object_special)
    message(FATAL_ERROR "tests/objectSpecial needs swg_client_object_special (add_subdirectory(src/client) first)")
endif()

get_filename_component(SWG_OS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

add_executable(object_special_unit_test object_special_unit_test.cpp)
target_link_libraries(object_special_unit_test PRIVATE swg_client_object_special swg_shared_config swg_shared_file)
target_include_directories(object_special_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_OS_ROOT}/tests/clientGraphics ${SWG_OS_ROOT}/tests/foundation)
add_test(NAME object_special_unit_test COMMAND object_special_unit_test)
