# World tests (src/client/game/core: Game, Scene / NetworkScene / GroundScene).
#   camera_option_persistence_test : the camera options (field of view, far planes) saved by LocalMachineOptionManager and read back at the next start, in an
#                                    isolated working directory.
# As part of the top-level build: add_subdirectory(tests/world) (after src/client).
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_game_core)
    message(FATAL_ERROR "tests/world needs swg_client_game_core (src/client/game/core)")
endif()

get_filename_component(SWG_WORLD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

add_executable(camera_option_persistence_test camera_option_persistence_test.cpp)
target_link_libraries(camera_option_persistence_test PRIVATE swg_client_game_core swg_shared_utility_services)
target_include_directories(camera_option_persistence_test PRIVATE ${SWG_WORLD_ROOT}/tests/foundation)
swg_target_warnings(camera_option_persistence_test)
add_test(NAME camera_option_persistence_test COMMAND camera_option_persistence_test)
set_tests_properties(camera_option_persistence_test PROPERTIES TIMEOUT 120)
