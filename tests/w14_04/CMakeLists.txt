# Music and UI sound tests.  Every test name starts with "w14_04_" (ctest -R "^w14_04_").  Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w14_04_music_world_test  GameMusicManager (install, update, remove) over the PRODUCTION world (GameMusicBindings): a real TerrainObject (stub
#                             appearance) and a real CreatureObject drive the zone / combat / death / incapacitation music through a recorded audio (no client assets)
#   w14_04_ui_sound_test  CuiSoundManager (play, restart, findSoundPath) over the real Audio library and the recording Miles shim: the Miles calls
#                             equal those of Audio::playSound for the mapped path; the radial menu / mail / ship / UI canvas seams
get_filename_component(SWG_W1404_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
foreach(dep swg_client_game_core swg_client_music swg_client_screen_hosts swg_client_audio swg_client_userinterface)
    if(NOT TARGET ${dep})
        message(STATUS "tests/w14_04: ${dep} not configured -- skipped")
        return()
    endif()
endforeach()

set(SWG_W1404_LIBS swg_client_game_core swg_client_music swg_client_screen_hosts swg_client_audio swg_client_userinterface swg_client_game_object swg_client_game_object_template
    swg_client_game_command swg_client_game_ship swg_shared_utility swg_shared_file swg_shared_config swg_shared_object swg_shared_terrain_appearance swg_shared_diagnostics)

add_executable(w14_04_music_world_test w14_04_music_world_test.cpp)
target_link_libraries(w14_04_music_world_test PRIVATE ${SWG_W1404_LIBS})
target_include_directories(w14_04_music_world_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W1404_ROOT}/tests/foundation)
target_compile_definitions(w14_04_music_world_test PRIVATE NOMINMAX)
target_compile_features(w14_04_music_world_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w14_04_music_world_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w14_04_music_world_test COMMAND w14_04_music_world_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w14_04_music_world_test PROPERTIES TIMEOUT 300)

add_executable(w14_04_ui_sound_test w14_04_ui_sound_test.cpp ${SWG_W1404_ROOT}/tests/audio/MilesShim.cpp)
target_link_libraries(w14_04_ui_sound_test PRIVATE ${SWG_W1404_LIBS})
target_include_directories(w14_04_ui_sound_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W1404_ROOT}/tests/audio ${SWG_W1404_ROOT}/tests/assets ${SWG_W1404_ROOT}/tests/foundation)
target_compile_definitions(w14_04_ui_sound_test PRIVATE NOMINMAX)
target_compile_features(w14_04_ui_sound_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w14_04_ui_sound_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w14_04_ui_sound_test COMMAND w14_04_ui_sound_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w14_04_ui_sound_test PROPERTIES TIMEOUT 600)
