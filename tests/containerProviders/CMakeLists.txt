# swgClientUserInterface container provider tests; every test name starts with "containerproviders":
#   containerproviders_unit_test   SwgCuiContainerProvider / Default / Poi / filters with hand-derived expectations
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/containers/providers) and add_subdirectory(tests/containerProviders).
get_filename_component(SWG_CPROV_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_swgcui_container_providers AND TARGET swg_client_cui_icons AND TARGET swg_client_game_object_template)
    add_executable(containerproviders_unit_test containerproviders_unit_test.cpp)
    target_link_libraries(containerproviders_unit_test PRIVATE swg_client_swgcui_container_providers swg_client_cui_icons swg_client_game_object_template swg_shared_utility swg_shared_file
        swg_shared_config swg_shared_diagnostics)
    target_include_directories(containerproviders_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CPROV_ROOT}/tests/foundation)
    add_test(NAME containerproviders_unit_test COMMAND containerproviders_unit_test)
    set_tests_properties(containerproviders_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(containerproviders_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
