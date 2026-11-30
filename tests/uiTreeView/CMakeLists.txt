# UITreeView, UITreeViewStyle, UITreeView::DataNode and the UIDeformer classes.  Every test name starts with "w13_05_" (ctest -R w13_05_).
#   w13_05_uitreeview_test            hand-derived behaviour of the data nodes, the tree rows / selection / hit test / input, the style, the wave / HUD / rotate deformers and the
#                                     loader (a DeformerWave in a page is an effector object that never takes the keyboard focus)
# As part of the top-level build: add_subdirectory(uiTreeView) in tests/CMakeLists.txt.
get_filename_component(SWG_W13_05_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_ui_data)
    add_executable(w13_05_uitreeview_test w13_05_uitreeview_test.cpp)
    target_link_libraries(w13_05_uitreeview_test PRIVATE swg_client_ui_data swg_client_ui swg_shared_file swg_shared_config)
    target_include_directories(w13_05_uitreeview_test PRIVATE ${SWG_W13_05_ROOT}/tests/ui ${SWG_W13_05_ROOT}/tests/foundation)
    add_test(NAME w13_05_uitreeview_test COMMAND w13_05_uitreeview_test)
    set_tests_properties(w13_05_uitreeview_test PROPERTIES TIMEOUT 900)
    if(MSVC)
        target_compile_options(w13_05_uitreeview_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
