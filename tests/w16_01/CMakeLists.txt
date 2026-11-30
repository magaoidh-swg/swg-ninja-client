# UI drag and drop end to end.  Every test name starts with "w16_01_" (ctest -R ^w16_01_):
#   w16_01_drag_unit_test      the UI library side with hand-derived expectations: the drag list parser / AcceptsDragType, GetCustomDragWidget offsets, IsDropOk, the drag start
#                              past the threshold, SetDragEcho, the echo drawing of Render, the drag cursors, the hover press of auto-press buttons, UIPage::UpdateUnderMouse and the
#                              Notify tail, SetDragButton
#   w16_01_consumer_test       the game consumers through the real message flow: SwgCuiToolbar slot drops (from outside, slot to slot, cancelled), SwgCuiHud's drop onto the world
#                              (DragOver, DragEnd with the pick point and the echo offset), WorldDropHost's chat tab drag test
# As part of the top-level build: add_subdirectory(tests/w16_01) after tests/ui and tests/toolbar.
get_filename_component(SWG_W16_01_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_ui)
    add_executable(w16_01_drag_unit_test w16_01_drag_unit_test.cpp)
    target_link_libraries(w16_01_drag_unit_test PRIVATE swg_client_ui)
    target_include_directories(w16_01_drag_unit_test PRIVATE ${SWG_W16_01_ROOT}/tests/foundation)
    add_test(NAME w16_01_drag_unit_test COMMAND w16_01_drag_unit_test)
    set_tests_properties(w16_01_drag_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w16_01_drag_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

if(TARGET swg_client_toolbar)
    # WorldDropHost.cpp is compiled in directly: the screen hosts library would bring the whole game
    add_executable(w16_01_consumer_test w16_01_consumer_test.cpp ${SWG_W16_01_ROOT}/src/client/cuiGame/hosts/WorldDropHost.cpp)
    target_link_libraries(w16_01_consumer_test PRIVATE swg_client_toolbar swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w16_01_consumer_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W16_01_ROOT}/tests/foundation ${SWG_W16_01_ROOT}/tests/cuiCore
        ${SWG_W16_01_ROOT}/src/client/cuiGame/hosts)
    target_compile_definitions(w16_01_consumer_test PRIVATE NOMINMAX)
    add_test(NAME w16_01_consumer_test COMMAND w16_01_consumer_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w16_01_consumer_test PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(w16_01_consumer_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
