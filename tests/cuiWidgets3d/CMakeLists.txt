# CUI 3D object widget tests: the CuiWidget3d helpers and CuiInventoryState.
#   cui_widgets3d_unit_test      behaviour with hand-derived expectations (no client install)
# As part of the top-level build: add_subdirectory(tests/cuiWidgets3d).  Select with: ctest -R cui_widgets3d
get_filename_component(SWG_CUI3D_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_cui_widgets3d)
    add_executable(cui_widgets3d_unit_test cui_widgets3d_unit_test.cpp)
    target_link_libraries(cui_widgets3d_unit_test PRIVATE swg_client_cui_widgets3d)
    target_include_directories(cui_widgets3d_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CUI3D_ROOT}/tests/foundation)
    target_link_options(cui_widgets3d_unit_test PRIVATE /MAP)
    add_test(NAME cui_widgets3d_unit_test COMMAND cui_widgets3d_unit_test)
    set_tests_properties(cui_widgets3d_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(cui_widgets3d_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
