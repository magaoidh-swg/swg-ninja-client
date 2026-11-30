# Player object callback tests (ctest regex w10j_03_).
#   w10j_03_player_callbacks_test  PlayerObject::setPlayerSpecificCallbacks and the command / experience / variable change callbacks it installs (hand-derived
#                                   expectations, no assets)
# As part of the top-level build: add_subdirectory(tests/w10j_03) (after tests/screenHosts).
get_filename_component(SWG_W10J03_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_game_player AND TARGET swg_client_game_object_template)
    add_executable(w10j_03_player_callbacks_test w10j_03_player_callbacks_test.cpp)
    target_link_libraries(w10j_03_player_callbacks_test PRIVATE swg_client_game_player swg_client_game_object_template)
    target_include_directories(w10j_03_player_callbacks_test PRIVATE ${SWG_W10J03_ROOT}/tests/foundation)
    add_test(NAME w10j_03_player_callbacks_test COMMAND w10j_03_player_callbacks_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w10j_03_player_callbacks_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w10j_03_player_callbacks_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
