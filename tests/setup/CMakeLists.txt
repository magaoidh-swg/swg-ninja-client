# Tests of the setup program (SwgClientSetup). None of them opens a window.
#
#   setup_unit_test   logic layer (text semantics, options.cfg reader/writer quirks, command line, launch checks, crash-dump handling,
#                     registry values) -- the registry tests run against a private key mapped over HKEY_CURRENT_USER with
#                     RegOverridePredefKey, never against the user's SwgClient key
set(SWG_SETUP_RC "${CMAKE_SOURCE_DIR}/src/game/client/application/SwgClientSetup/SwgClientSetup.rc")

add_executable(setup_unit_test setup_unit_test.cpp SetupTestSupport.cpp ${SWG_SETUP_RC})
target_link_libraries(setup_unit_test PRIVATE swg_client_setup_logic)
target_include_directories(setup_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(setup_unit_test PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /D_CRT_SECURE_NO_WARNINGS /utf-8>)
add_test(NAME setup_unit_test COMMAND setup_unit_test)
