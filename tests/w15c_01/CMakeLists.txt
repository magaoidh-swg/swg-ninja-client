# Tests (chat and CUI manager wiring: the production ChatLogManager host, startChatReply, the chat window's command line callouts, the CuiPreferences callbacks of the
# tangible objects, the HUD inspection line, SwgCuiManager's stopSounds).  Every test name starts with "w15c_01_" (ctest -R ^w15c_01_).  Part of the top-level build:
# add_subdirectory(tests/w15c_01) (after tests/w14_02).
#   w15c_01_hooks_test   the hooks are non-null after the production install and forward to the existing functions: ChatLogManager::gameStart opens the log under the player path
#                        (profiles/<login>/<cluster>/<player id>_chatlog.txt) and flush writes the lines, the reply text "/tell <last sender> " from a tell received through
#                        CuiInstantMessageManager, the chat window strategy's callouts, the TangibleObject receiver on the interesting appearance callback, SwgCuiCoreHost::stopSounds
get_filename_component(SWG_W15C01_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_screen_hosts)
    message(STATUS "tests/w15c_01: swg_client_screen_hosts not configured -- skipped")
    return()
endif()

set(SWG_W15C01_LIBS swg_client_screen_hosts swg_client_game_object swg_client_game_object_template swg_shared_object swg_shared_localization swg_shared_utility swg_shared_file
    swg_shared_config swg_shared_diagnostics)
if(TARGET swg_client_swgcui_core_bindings)
    list(APPEND SWG_W15C01_LIBS swg_client_swgcui_core_bindings)
    set(SWG_W15C01_DEFS SWG_W15C01_CORE_BINDINGS=1)
endif()

add_executable(w15c_01_hooks_test w15c_01_hooks_test.cpp)
target_link_libraries(w15c_01_hooks_test PRIVATE ${SWG_W15C01_LIBS})
target_include_directories(w15c_01_hooks_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W15C01_ROOT}/tests/foundation ${SWG_W15C01_ROOT}/tests/common ${SWG_W15C01_ROOT}/tests/clientGraphics)
target_compile_definitions(w15c_01_hooks_test PRIVATE NOMINMAX ${SWG_W15C01_DEFS})
target_compile_features(w15c_01_hooks_test PRIVATE cxx_std_17)
add_test(NAME w15c_01_hooks_test COMMAND w15c_01_hooks_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w15c_01_hooks_test PROPERTIES TIMEOUT 180)
if(MSVC)
    target_compile_options(w15c_01_hooks_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
