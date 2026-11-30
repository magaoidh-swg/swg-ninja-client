# Every per-frame rule behaves as at the original's 30 frames a second.  Every name starts with "w34_00_" (ctest -R ^w34_00_).
#   w34_00_per_frame_rules_test the paced rules at 30 / 60 / 144 / 240 frames a second against the v1.0 path at the original's 30 over the same real time (within one
#                              frame of the original's pacing); at 30 and 20 bit for bit the v1.0 path; the v1.0 twin at 144 shows the difference the pacing removes
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W3400_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_game_spaceControl AND TARGET swg_client_cui_space_navigation AND TARGET swg_client_screen_hosts AND TARGET swg_client_game_player AND TARGET swg_shared_inputMap)
    foreach(w34_test w34_00_per_frame_rules_test)
        if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${w34_test}.cpp)
            add_executable(${w34_test} ${w34_test}.cpp)
            target_link_libraries(${w34_test} PRIVATE swg_client_cui_space_navigation swg_client_game_spaceControl swg_client_screen_hosts swg_client_game_object
                swg_client_game_object_template swg_client_game_camera swg_client_game_player swg_client_game_ship swg_shared_inputMap swg_shared_utility_services
                swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
            target_include_directories(${w34_test} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W3400_ROOT}/tests/w23_05 ${SWG_W3400_ROOT}/tests/foundation
                ${SWG_W3400_ROOT}/tests/common ${SWG_W3400_ROOT}/tests/clientGraphics)
            target_compile_features(${w34_test} PRIVATE cxx_std_17)
            target_compile_definitions(${w34_test} PRIVATE NOMINMAX)
            target_link_options(${w34_test} PRIVATE /MAP)
            if(MSVC)
                target_compile_options(${w34_test} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
            endif()
            add_test(NAME ${w34_test} COMMAND ${w34_test})
            set_tests_properties(${w34_test} PROPERTIES TIMEOUT 300)
        endif()
    endforeach()
endif()
