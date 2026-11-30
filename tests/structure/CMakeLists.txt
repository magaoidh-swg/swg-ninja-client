# structure tests (ClientInstallationSynchronizedUi, FactoryObject, BattlefieldMarkerObject, TurretObject, LotManager ...).
# As part of the top-level build: add_subdirectory(src/client/game/structure) and add_subdirectory(tests/structure).
#   structure_unit_test   behaviour tests (no assets)
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_game_structure)
    message(FATAL_ERROR "tests/structure needs swg_client_game_structure (add_subdirectory(src/client/game/structure) first)")
endif()

get_filename_component(SWG_ST_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

add_executable(structure_unit_test structure_unit_test.cpp)
target_link_libraries(structure_unit_test PRIVATE swg_client_game_structure)
target_include_directories(structure_unit_test PRIVATE ${SWG_ST_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(structure_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
if(MSVC)
    target_link_options(structure_unit_test PRIVATE /MAP)
endif()
add_test(NAME structure_unit_test COMMAND structure_unit_test)
set_tests_properties(structure_unit_test PROPERTIES TIMEOUT 120)
