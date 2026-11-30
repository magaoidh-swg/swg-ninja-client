# Tests of the remaining world pieces: terrain modification layers of buildings / flattened theaters, the client path, banners and flags, the CuiManager update and render steps, the
# end of loading.  Every test name starts with "w18_04_" (ctest -R ^w18_04_).  Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w18_04_wiring_test              LayerProperty, the terrain modification notification, GroundSceneReceiver's four messages, WorldRemaindersBindings, the CuiManager update steps.
#                                   The groups that read terrain files run only when the environment variable SWG_CLIENT_DIR names a game installation; they are skipped otherwise
get_filename_component(SWG_W1804_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET SwgClient)
    add_executable(w18_04_wiring_test w18_04_wiring_test.cpp)
    # the libraries of the client executable: the test exercises the same objects the application links
    target_link_libraries(w18_04_wiring_test PRIVATE $<TARGET_PROPERTY:SwgClient,LINK_LIBRARIES>)
    target_include_directories(w18_04_wiring_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W1804_ROOT}/tests/foundation ${SWG_W1804_ROOT}/tests/common ${SWG_W1804_ROOT}/tests/groundHud
                                                          ${SWG_W1804_ROOT}/src/client/terrain)
    target_compile_definitions(w18_04_wiring_test PRIVATE NOMINMAX)
    target_compile_features(w18_04_wiring_test PRIVATE cxx_std_17)
    target_link_options(w18_04_wiring_test PRIVATE /DEBUG)   # a pdb in Release: CrashTrace names the function of an access violation
    if(MSVC)
        target_compile_options(w18_04_wiring_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w18_04_wiring_test COMMAND w18_04_wiring_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w18_04_wiring_test PROPERTIES TIMEOUT 300)
endif()
