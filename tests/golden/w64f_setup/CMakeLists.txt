# tests/golden/w64f_setup -- the x64 SwgClientSetup_r.exe.  The test runs in the x86 and the x64 tree.
#   w64f_setup_memory_test       the memory figures of the first tab: x64 = the real values (GlobalMemoryStatusEx, no 4 GB cap), x86 = the original's
#                                capped values (GlobalMemoryStatus)
get_filename_component(SWG_W64F_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(TARGET swg_client_setup_logic)
    set(SWG_W64F_SETUP_TESTS ${SWG_W64F_ROOT}/tests/setup)
    set(SWG_W64F_SETUP_RC ${SWG_W64F_ROOT}/src/game/client/application/SwgClientSetup/SwgClientSetup.rc)
    add_executable(w64f_setup_memory_test w64f_setup_memory_test.cpp ${SWG_W64F_SETUP_TESTS}/SetupTestSupport.cpp ${SWG_W64F_SETUP_RC})
    target_link_libraries(w64f_setup_memory_test PRIVATE swg_client_setup_logic)
    target_include_directories(w64f_setup_memory_test PRIVATE ${SWG_W64F_SETUP_TESTS})
    target_compile_options(w64f_setup_memory_test PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /D_CRT_SECURE_NO_WARNINGS /utf-8>)
    add_test(NAME w64f_setup_memory_test COMMAND w64f_setup_memory_test)
    set_tests_properties(w64f_setup_memory_test PROPERTIES TIMEOUT 120)
endif()
