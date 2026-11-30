# tests: navigation and the cockpit -- the hyperspace stages (CockpitStage / CockpitLeaveStage / ThirdPersonStage and the stage data of scene/hyperspace.iff), the ten
# space command functions of CommandCppFuncs, the nebula command parser and the hyperspace map (/space.hyperspace).
# Every test name starts with "w23_05_" (ctest -R ^w23_05_).  Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w23_05_stage_test         HyperspaceStages: the layouts, the iff loader (synthetic scene/hyperspace.iff), the sound cache and the exit chain, the helpers (findTopMostRootObject,
#                             findShipCameraCell, disableOtherObjectsThisFrame), the stage clocks (isDone / alter) and the begin / draw / finish flow on a real ShipObject and CockpitCamera
#   w23_05_command_test       the ten command functions with scripted seams and a real ShipObject: the messages they send (ClientCommandQueue hashes, CuiActionManager actions)
#   w23_05_nebula_test        /nebula: the sub-parser table and every performParsing branch against NebulaManagerClient::Config and CuiPreferences
#   w23_05_hyperspace_test    SwgCuiHyperspaceMap on a synthetic "/space.hyperspace" page (the real widgets): the constructor, the system buttons, formatSystemLocation, the cancel flow
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W2305_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

foreach(dep swg_client_cui_space_navigation swg_client_game_spaceControl swg_client_screen_hosts)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "tests/w23_05 needs ${dep}: add the package's source directories first")
    endif()
endforeach()

set(SWG_W2305_COMMON_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2305_ROOT}/tests/foundation ${SWG_W2305_ROOT}/tests/common ${SWG_W2305_ROOT}/tests/clientGraphics)

function(swg_w2305_test name)
    cmake_parse_arguments(T "" "TIMEOUT" "LIBS;INCLUDES" ${ARGN})
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE ${T_LIBS})
    target_include_directories(${name} PRIVATE ${SWG_W2305_COMMON_INCLUDES} ${T_INCLUDES})
    target_compile_features(${name} PRIVATE cxx_std_17)
    target_compile_definitions(${name} PRIVATE NOMINMAX)
    if(NOT T_TIMEOUT)
        set(T_TIMEOUT 180)
    endif()
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${T_TIMEOUT})
    target_link_options(${name} PRIVATE /MAP)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endfunction()

set(SWG_W2305_LIBS swg_client_cui_space_navigation swg_client_game_spaceControl swg_client_screen_hosts swg_client_game_object swg_client_game_object_template swg_shared_utility
    swg_shared_file swg_shared_config swg_shared_diagnostics)

swg_w2305_test(w23_05_stage_test LIBS ${SWG_W2305_LIBS})
swg_w2305_test(w23_05_command_test LIBS ${SWG_W2305_LIBS} swg_client_game_command swg_shared_game_data)
swg_w2305_test(w23_05_nebula_test LIBS ${SWG_W2305_LIBS} swg_shared_command_parser swg_client_game_space_visuals swg_client_cui_settings)
swg_w2305_test(w23_05_hyperspace_test LIBS ${SWG_W2305_LIBS} swg_client_ui_data swg_client_ui_menu swg_shared_localization INCLUDES ${SWG_W2305_ROOT}/tests/communityManagers)
