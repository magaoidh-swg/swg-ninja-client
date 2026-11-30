# Command line tests: the CUI login is the default start-up path.  Select with: ctest -R w10i_04_
#   w10i_04_commandline_unit_test    SwgClient's CommandLine: no flags -> CUI; --cui accepted; --debug-scene; --legacy-login note; retired flags; replay stays off the CUI
get_filename_component(SWG_W10I04_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
add_executable(w10i_04_commandline_unit_test commandline_unit_test.cpp ${SWG_W10I04_ROOT}/src/game/client/application/SwgClient/CommandLine.cpp)
target_include_directories(w10i_04_commandline_unit_test PRIVATE ${SWG_W10I04_ROOT}/src/game/client/application/SwgClient)
target_compile_features(w10i_04_commandline_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w10i_04_commandline_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w10i_04_commandline_unit_test COMMAND w10i_04_commandline_unit_test)
set_tests_properties(w10i_04_commandline_unit_test PROPERTIES TIMEOUT 60)
