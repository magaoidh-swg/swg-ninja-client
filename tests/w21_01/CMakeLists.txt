# Tests of the single player (offline) hooks of the client application.  Every test name starts with "w21_01_" (ctest -R ^w21_01_).
# Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w21_01_offline_bindings_test   the single player hooks: SwgCuiLoginHost startGroundScene / the single player flag on Game, the datapad host's offline teleport,
#                                  nothing built without the scene file (no client install needed)
get_filename_component(SWG_W2101_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

# ---- the bindings (the libraries of the client executable) -------------------------------------------------------------------------------------------------------
if(TARGET SwgClient)
    add_executable(w21_01_offline_bindings_test w21_01_offline_bindings_test.cpp)
    target_link_libraries(w21_01_offline_bindings_test PRIVATE $<TARGET_PROPERTY:SwgClient,LINK_LIBRARIES>)
    target_include_directories(w21_01_offline_bindings_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2101_ROOT}/tests/foundation)
    target_compile_definitions(w21_01_offline_bindings_test PRIVATE NOMINMAX)
    target_compile_features(w21_01_offline_bindings_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w21_01_offline_bindings_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w21_01_offline_bindings_test COMMAND w21_01_offline_bindings_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w21_01_offline_bindings_test PROPERTIES TIMEOUT 180)
endif()
