# SwgCui login / character-select tests.
#   swgcui_login_unit_test   hand-derived expectations (ping tracker, cached avatar IFF, simulated clusters, scene selection, splash)
# As part of the top-level build: add_subdirectory(swgCuiLogin) in tests/CMakeLists.txt.
get_filename_component(SWG_LOGIN_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(TARGET swg_client_swgcui_login)
    add_executable(swgcui_login_unit_test swgcui_login_unit_test.cpp)
    target_link_libraries(swgcui_login_unit_test PRIVATE swg_client_swgcui_login swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(swgcui_login_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_LOGIN_ROOT}/tests/foundation)
    add_test(NAME swgcui_login_unit_test COMMAND swgcui_login_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(swgcui_login_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(swgcui_login_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
