# Community managers tests: CommunityManager, ClientTextManager, CustomerServiceManager, MatchMakingManager (+ MatchMakingId /
# MatchMakingResult) and ProsePackageManagerClient.  Standalone:
#   cmake -S tests/communityManagers -B build/communityManagers -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#
# communitymanagers_unit_test : behaviour of the managers (known answers; the real packed messages; the profile files).
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_communitymanagers_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
    get_filename_component(SWG_CMT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
    add_subdirectory(${SWG_CMT_ROOT}/src/client/game/community ${CMAKE_BINARY_DIR}/src_client_game_community)
else()
    get_filename_component(SWG_CMT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
endif()

# TestHarness.h (the CHECK macros) lives in tests/localization/lowimage
set(SWG_LOWIMAGE_SRC "${SWG_CMT_ROOT}/tests/localization/lowimage")

enable_testing()

add_executable(communitymanagers_unit_test communitymanagers_unit_test.cpp unit_community.cpp unit_text.cpp unit_service.cpp unit_matchmaking.cpp)
target_link_libraries(communitymanagers_unit_test PRIVATE swg_client_game_community)
target_include_directories(communitymanagers_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_LOWIMAGE_SRC})
target_compile_options(communitymanagers_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
add_test(NAME communitymanagers_unit_test COMMAND communitymanagers_unit_test)
set_tests_properties(communitymanagers_unit_test PROPERTIES TIMEOUT 120)
