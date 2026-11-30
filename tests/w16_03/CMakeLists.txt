# Remaining UI library classes and render paths: UIEllipse, UIProgressbar(+Style), UIBoundary / UIBoundaryPolygon
# UIWidgetBoundaries (the UIButton margin hot spot), UIGrid, the template tooltip, UIVolumePage keyboard navigation, the per-vertex colour line path of the engine
# canvas.  Every test name starts with "w16_03_" (ctest -R ^w16_03_).
#   w16_03_unit_test          hand-derived behaviour of the new classes (ellipse geometry, progress bar positions, polygon hit tests, button hot spot, volume page keys,
#                             grid properties, template tooltip) with recording canvases
#   w16_03_cui_test  the engine canvas' per-vertex colour line entry (CuiLayer::EngineCanvas::RenderLines) without a device
# As part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
get_filename_component(SWG_W16_03_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(SWG_W16_03_VOLUMEPAGE_DIR ${SWG_W16_03_ROOT}/src/client/swgUserInterface/toolbar/widgets)

if(TARGET swg_client_ui_menu)
    add_executable(w16_03_unit_test w16_03_unit_test.cpp ${SWG_W16_03_VOLUMEPAGE_DIR}/UIVolumePage.cpp)
    target_link_libraries(w16_03_unit_test PRIVATE swg_client_ui_menu swg_shared_file swg_shared_config)
    target_include_directories(w16_03_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W16_03_VOLUMEPAGE_DIR} ${SWG_W16_03_ROOT}/tests/ui ${SWG_W16_03_ROOT}/tests/foundation)
    add_test(NAME w16_03_unit_test COMMAND w16_03_unit_test)
    set_tests_properties(w16_03_unit_test PROPERTIES TIMEOUT 600)
    if(MSVC)
        target_compile_options(w16_03_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

# the engine canvas of the UI <-> engine bridge, without a graphics device
if(TARGET swg_client_userinterface)
    add_executable(w16_03_cui_test w16_03_cui_test.cpp)
    target_link_libraries(w16_03_cui_test PRIVATE swg_client_userinterface swg_shared_localization swg_shared_file swg_shared_config)
    target_include_directories(w16_03_cui_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W16_03_ROOT}/tests/foundation)
    add_test(NAME w16_03_cui_test COMMAND w16_03_cui_test)
    set_tests_properties(w16_03_cui_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w16_03_cui_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
