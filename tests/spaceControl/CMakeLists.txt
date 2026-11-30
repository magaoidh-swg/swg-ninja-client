# spaceControl tests: ship controllers, cameras, targeting, effect managers.
#   space_control_unit_test  asset free behaviour tests
# As part of the top-level build: add_subdirectory(src/client/game/spaceControl), add_subdirectory(tests/spaceControl).
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_game_spaceControl)
    message(FATAL_ERROR "tests/spaceControl needs swg_client_game_spaceControl (add_subdirectory(src/client/game/spaceControl) first)")
endif()

enable_testing()

add_executable(space_control_unit_test space_control_unit_test.cpp)
target_link_libraries(space_control_unit_test PRIVATE swg_client_game_spaceControl)
target_compile_features(space_control_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(space_control_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /utf-8)
endif()
add_test(NAME space_control_unit_test COMMAND space_control_unit_test)
set_tests_properties(space_control_unit_test PROPERTIES TIMEOUT 120)
