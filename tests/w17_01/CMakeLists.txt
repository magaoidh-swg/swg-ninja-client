# Tests of the start-up wiring (managers that have to be driven, hosts and hooks that have to be installed).  Every test name starts with "w17_01_"
# (ctest -R ^w17_01_).  Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w17_01_wiring_test   no assets: GroundScene's manager updates (community, match making, away from keyboard, playback scripts), the seams bound by
#                        SetupClientGame::bindWiringSeams (flora collision, surface properties, glow line of sight), the AwayFromKeyBoardManager host + install + toggle,
#                        the mediator / toolbar / workspace / macro / chat output bindings, CuiIoWin's machine option and pointer toggled action, GroundHudBindings, the
#                        NewbieTutorialRequest receiver, the core and fly text bindings
#   w17_01_hosts_test    the application's ManagersHost (ClientGameHosts.cpp compiled into the test): console output, conversation actions, performAction, confirm delete
get_filename_component(SWG_W1701_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET SwgClient)
    message(STATUS "tests/w17_01: SwgClient not configured -- skipped")
    return()
endif()

foreach(t w17_01_wiring_test w17_01_hosts_test)
    if(t STREQUAL "w17_01_hosts_test")
        add_executable(${t} ${t}.cpp ${SWG_W1701_ROOT}/src/game/client/application/SwgClient/ClientGameHosts.cpp)
        target_include_directories(${t} PRIVATE ${SWG_W1701_ROOT}/src/game/client/application/SwgClient)
    else()
        add_executable(${t} ${t}.cpp)
    endif()
    # the libraries of the client executable: the tests exercise the same objects the application links
    target_link_libraries(${t} PRIVATE $<TARGET_PROPERTY:SwgClient,LINK_LIBRARIES>)
    target_include_directories(${t} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W1701_ROOT}/tests/foundation ${SWG_W1701_ROOT}/tests/common ${SWG_W1701_ROOT}/tests/groundHud)
    target_compile_definitions(${t} PRIVATE NOMINMAX)
    target_compile_features(${t} PRIVATE cxx_std_17)
    target_link_options(${t} PRIVATE /DEBUG)   # a pdb in Release: CrashTrace names the function of an access violation
    if(MSVC)
        target_compile_options(${t} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME ${t} COMMAND ${t} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(${t} PROPERTIES TIMEOUT 300)
endforeach()
