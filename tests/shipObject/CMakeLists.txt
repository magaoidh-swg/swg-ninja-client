# shipObject tests: ShipObject, ShipObjectAttachments / Effects, ShipBitArray, DynamicDebrisObject.
#   ship_object_unit_test    asset free behaviour tests
# As part of the top-level build: add_subdirectory(src/client/game/ship), add_subdirectory(tests/shipObject).
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_game_ship)
    message(FATAL_ERROR "tests/shipObject needs swg_client_game_ship (add_subdirectory(src/client/game/ship) first)")
endif()

get_filename_component(SWG_SO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

add_executable(ship_object_unit_test ship_object_unit_test.cpp)
target_link_libraries(ship_object_unit_test PRIVATE swg_client_game_ship swg_client_game_object_template)
target_include_directories(ship_object_unit_test PRIVATE ${SWG_SO_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(ship_object_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME ship_object_unit_test COMMAND ship_object_unit_test)
set_tests_properties(ship_object_unit_test PROPERTIES TIMEOUT 120)
