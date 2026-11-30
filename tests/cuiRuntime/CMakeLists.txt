# CUI runtime tests.  Select with: ctest -R cui_runtime
#   cui_runtime_unit_test          MouseCursor, hand-derived expectations
get_filename_component(SWG_CUIRT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_userinterface)
    add_executable(cui_runtime_unit_test cui_runtime_unit_test.cpp)
    target_link_libraries(cui_runtime_unit_test PRIVATE swg_client_userinterface swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(cui_runtime_unit_test PRIVATE ${SWG_CUIRT_ROOT}/tests/foundation)
    add_test(NAME cui_runtime_unit_test COMMAND cui_runtime_unit_test)
    set_tests_properties(cui_runtime_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(cui_runtime_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
