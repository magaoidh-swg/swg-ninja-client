# SwgClientSetup's renderer choice.  Every test is named vkd_01_* (ctest -R ^vkd_01_).
#   vkd_01_options           x86 AND x64: the options file.  x64: [ClientImprovements] renderer=vulkan round trip, absent / d3d9 = Direct3D 9, nothing else in the file
#                            moves, the client's own ConfigFile finds the key through swgemu.cfg's .include.  x86: the section is ignored and never written.
#   vkd_01_binary            the built SwgClientSetup_r.exe: the renderer choice is in the x64 program and in none of the x86 one
#   vkd_01_probe_missing     x64: the Vulkan loader or the DXVK library missing (simulated) -> not usable, with the reason; the Information rows' text
set(SWG_SETUP_SRC "${CMAKE_SOURCE_DIR}/src/game/client/application/SwgClientSetup")
set(SWG_SETUP_RC "${SWG_SETUP_SRC}/SwgClientSetup.rc")
set(SWG_SETUP_TEST_SUPPORT "${CMAKE_SOURCE_DIR}/tests/setup/SetupTestSupport.cpp")

if(TARGET swg_client_setup_logic)
    add_executable(vkd_01_options_test vkd_01_options_test.cpp ${SWG_SETUP_TEST_SUPPORT} ${SWG_SETUP_RC})
    target_link_libraries(vkd_01_options_test PRIVATE swg_client_setup_logic)
    target_link_libraries(vkd_01_options_test PRIVATE swg_shared_config)
    target_include_directories(vkd_01_options_test PRIVATE ${CMAKE_SOURCE_DIR}/tests/setup)
    target_compile_options(vkd_01_options_test PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /D_CRT_SECURE_NO_WARNINGS /utf-8>)
    add_test(NAME vkd_01_options COMMAND vkd_01_options_test)
    set_tests_properties(vkd_01_options PROPERTIES TIMEOUT 120)
endif()

if(SWG_PYTHON AND EXISTS "${SWG_PYTHON}" AND TARGET SwgClientSetup)
    set(_vkd01_arch x64)
    add_test(NAME vkd_01_binary COMMAND ${SWG_PYTHON} -I ${CMAKE_CURRENT_SOURCE_DIR}/check_vkd_01_binary.py $<TARGET_FILE:SwgClientSetup> ${_vkd01_arch})
    set_tests_properties(vkd_01_binary PROPERTIES TIMEOUT 120)
endif()

if(SWG_VULKAN AND TARGET swg_client_setup_logic)
    add_executable(vkd_01_probe_test vkd_01_probe_test.cpp ${SWG_SETUP_TEST_SUPPORT} ${SWG_SETUP_RC})
    target_link_libraries(vkd_01_probe_test PRIVATE swg_client_setup_logic)
    target_include_directories(vkd_01_probe_test PRIVATE ${CMAKE_SOURCE_DIR}/tests/setup)
    target_compile_options(vkd_01_probe_test PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /D_CRT_SECURE_NO_WARNINGS /utf-8>)
    add_test(NAME vkd_01_probe_missing COMMAND vkd_01_probe_test missing)
    set_tests_properties(vkd_01_probe_missing PROPERTIES TIMEOUT 120)
endif()
