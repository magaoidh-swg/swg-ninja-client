# Tests (one ctest regex selects them: ^w29_06_)
#   w29_06_config_test  ConfigClientGame::getShowClientRegionChanges (default true)
cmake_minimum_required(VERSION 3.16)

add_executable(w29_06_config_test w29_06_config_test.cpp)
target_link_libraries(w29_06_config_test PRIVATE swg_client_game_camera swg_shared_config swg_shared_foundation)
target_compile_features(w29_06_config_test PRIVATE cxx_std_17)
add_test(NAME w29_06_config_test COMMAND w29_06_config_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w29_06_config_test PROPERTIES TIMEOUT 120)

if(MSVC)
    target_compile_options(w29_06_config_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
