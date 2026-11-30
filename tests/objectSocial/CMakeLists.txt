# GroupObject / GuildObject / ClientMissionObject tests.
# As part of the top-level build: add_subdirectory(src/client/game/objectSocial) and add_subdirectory(tests/objectSocial).
#
# object_social_unit_test   wire layouts written byte by byte from the constructors, callbacks and Transceiver messages, lookups, the mission type table with an
#                           independent CRC, the mission bag handling (no assets)
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_game_object_social)
    message(FATAL_ERROR "tests/objectSocial needs swg_client_game_object_social (add_subdirectory(src/client/game/objectSocial) first)")
endif()

get_filename_component(SWG_OS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

add_executable(object_social_unit_test object_social_unit_test.cpp)
target_link_libraries(object_social_unit_test PRIVATE swg_client_game_object_social)
target_include_directories(object_social_unit_test PRIVATE ${SWG_OS_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(object_social_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME object_social_unit_test COMMAND object_social_unit_test)
set_tests_properties(object_social_unit_test PROPERTIES TIMEOUT 120)
