# The HDR output's request, display state, DXVK's extension interfaces and the route choice of the Direct3D 9 plugin
# (src/client/graphics/Direct3d9/HdrDisplay.h, Direct3d9Hdr.h).  Every test is named dxv_hd_* (ctest -R ^dxv_hd_).  No test shows a window or changes
# the display: the windows are never shown, and nothing sets a colour space or presents in HDR.
#
#   dxv_hd_choice_test   no device: the route choice (scRGB / HDR10 / SDR / unavailable and every reason), the paper white and peak sources, the test
#                        switch SWG_HDR_DISPLAY, the log texts
#   dxv_hd_display_test  no device: what Windows says about the monitor of a hidden window (advanced colour, SDR white level, DXGI luminance), for the
#                        window at the origin and for a hidden window on every monitor; records this machine's answers
#   dxv_hd_mock_test     recon_s207_r.dll on the tracing Direct3D 9 / 9Ex mock (the "system" Direct3D 9 to the plugin): with the request on the Direct3D
#                        call trace equals the trace with it off, one "unavailable" line, no call by the HDR code; enabled=0 logs nothing

add_executable(dxv_hd_choice_test dxv_hd_choice_test.cpp $<TARGET_OBJECTS:swg_test_no_error_dialogs>)
target_link_libraries(dxv_hd_choice_test PRIVATE swg_d3d9_hdr)
swg_target_warnings(dxv_hd_choice_test)
add_test(NAME dxv_hd_choice_test COMMAND dxv_hd_choice_test)
set_tests_properties(dxv_hd_choice_test PROPERTIES TIMEOUT 60)

add_executable(dxv_hd_display_test dxv_hd_display_test.cpp $<TARGET_OBJECTS:swg_test_no_error_dialogs>)
target_link_libraries(dxv_hd_display_test PRIVATE swg_d3d9_hdr)
swg_target_warnings(dxv_hd_display_test)
add_test(NAME dxv_hd_display_test COMMAND dxv_hd_display_test)
set_tests_properties(dxv_hd_display_test PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)

if(TARGET recon_s207_r)
    add_executable(dxv_hd_mock_test dxv_hd_mock_test.cpp ${CMAKE_SOURCE_DIR}/tests/graphics/mock_d3d9.cpp $<TARGET_OBJECTS:swg_test_no_error_dialogs>)
    target_link_libraries(dxv_hd_mock_test PRIVATE swg_client_graphics swg_client_graphics_standins d3d9 ddraw dxguid)
    target_include_directories(dxv_hd_mock_test PRIVATE ${CMAKE_SOURCE_DIR}/tests/graphics ${CMAKE_SOURCE_DIR}/src/client/graphics/Direct3d9)
    add_dependencies(dxv_hd_mock_test recon_s207_r)
    swg_target_warnings(dxv_hd_mock_test)
    target_compile_options(dxv_hd_mock_test PRIVATE /wd4100 /wd4505)
    add_test(NAME dxv_hd_mock_test COMMAND dxv_hd_mock_test --recon "$<TARGET_FILE:recon_s207_r>")
    set_tests_properties(dxv_hd_mock_test PROPERTIES TIMEOUT 300)
endif()
