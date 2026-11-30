# entertainer music tests.
#   w12_06_performance_test   PlayerMusicManager::Musician / ParticleSystem and the band logic (alter, queueFlourish, start / stopPerformance, checkStatus) on real
#                             CreatureObjects and particle effect appearances, with the song / particle tables as DTII data tables and a recording clientAudio
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_performance swg_client_game_object swg_client_game_object_template swg_client_particle_runtime swg_client_particle_template)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "tests/performance needs ${dep}")
    endif()
endforeach()

get_filename_component(SWG_W1206_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

add_executable(w12_06_performance_test w12_06_performance_test.cpp)
target_link_libraries(w12_06_performance_test PRIVATE swg_client_game_performance swg_client_game_object swg_client_game_object_template swg_client_particle_runtime
                      swg_client_particle_template swg_client_game_command)
target_include_directories(w12_06_performance_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W1206_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(w12_06_performance_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w12_06_performance_test COMMAND w12_06_performance_test)
set_tests_properties(w12_06_performance_test PROPERTIES TIMEOUT 180)
