# CUI core tests: CuiMediator, CuiMediatorFactory, CuiManagerManager, CuiIoWin state, CuiMessageBox registry,
# CuiLoadingManager, CuiSoundManager / SoundCanvas.
#   cui_core_unit_test   behaviour with hand-derived expectations
# As part of the top-level build: add_subdirectory(src/client/userInterface) is already part of src/client; add_subdirectory(tests/cuiCore).
get_filename_component(SWG_CUI_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_userinterface)
    add_executable(cui_core_unit_test cui_core_unit_test.cpp)
    target_link_libraries(cui_core_unit_test PRIVATE swg_client_userinterface swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(cui_core_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CUI_ROOT}/tests/foundation)
    add_test(NAME cui_core_unit_test COMMAND cui_core_unit_test)
    set_tests_properties(cui_core_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(cui_core_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
