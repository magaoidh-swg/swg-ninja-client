# SwgClientSetup's "Visual quality" page -- the picture upgrades of [ClientImprovements].  Every test is named dxv_vq_* (ctest -R ^dxv_vq_).
#   dxv_vq_options       the logic: the plugin's reading of every key (normalize / fromFileValue against the plugin's ranges), the lists offer only values inside
#                        the ranges, an untouched page writes nothing, a changed value is written and read back, a key the file had is kept (enabled=0 too),
#                        aa=smaa, renderer + the keys in one section, which controls are usable (only the HDR keys need DXVK; msaa 2x or more greys SMAA and the
#                        soft shadow edges; enabled=0 greys all), the page's sentences, and the client's own ConfigFile finds the keys through swgemu.cfg's .include
set(SWG_SETUP_SRC "${CMAKE_SOURCE_DIR}/src/game/client/application/SwgClientSetup")
set(SWG_SETUP_RC "${SWG_SETUP_SRC}/SwgClientSetup.rc")
set(SWG_SETUP_TEST_SUPPORT "${CMAKE_SOURCE_DIR}/tests/setup/SetupTestSupport.cpp")

if(TARGET swg_client_setup_logic)
    add_executable(dxv_vq_options_test dxv_vq_options_test.cpp ${SWG_SETUP_TEST_SUPPORT} ${SWG_SETUP_RC})
    target_link_libraries(dxv_vq_options_test PRIVATE swg_client_setup_logic swg_shared_config)
    target_include_directories(dxv_vq_options_test PRIVATE ${CMAKE_SOURCE_DIR}/tests/setup)
    target_compile_options(dxv_vq_options_test PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /D_CRT_SECURE_NO_WARNINGS /utf-8>)
    add_test(NAME dxv_vq_options COMMAND dxv_vq_options_test)
    set_tests_properties(dxv_vq_options PROPERTIES TIMEOUT 120)
endif()
