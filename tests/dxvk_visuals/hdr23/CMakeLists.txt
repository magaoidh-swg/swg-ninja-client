# The HDR swap chain, the convert pass and the highlights of the Direct3D 9 plugin (src/client/graphics/Direct3d9/Direct3d9Hdr.h).  Every test is named
# dxv_hdr23_* (ctest -R ^dxv_hdr23_).  No test shows a window or changes the display: the windows are never shown, the display state is forced with
# SWG_HDR_DISPLAY, and no colour space is set.
#
#   dxv_hdr23_math        no device: the convert pass's arithmetic (HdrConvert.h): the sRGB curve, scRGB, the roll-off, the program's arithmetic with its constants
#   dxv_hdr23_saturate    no device: the saturated variants of pixel programs on hand-made token streams (PixelSaturateRewriter.h), the per-draw rule
#   dxv_hdr23_shaders     no device: Direct3d9HdrShaders.h not stale against Direct3d9Hdr.hlsl, its tokens, the in-process compile (SKIP 77 without D3DCompiler_47)
#   dxv_hdr23_regen       scripts/build/Regen-HdrShaders.ps1 -Check: the header is what the SDK's fxc makes (SKIP 77 without fxc / another SDK)
#   dxv_hdr23_mock        the plugin on the tracing mock seen as DXVK (fake_dxvk_d3d9.dll): the state machine, the trace equivalence with hdr=0, the fallbacks of
#                         every Reset site, full screen, display changes, screen shots
add_executable(dxv_hdr23_math_test dxv_hdr23_math_test.cpp $<TARGET_OBJECTS:swg_test_no_error_dialogs>)
target_link_libraries(dxv_hdr23_math_test PRIVATE swg_d3d9_hdr)
swg_target_warnings(dxv_hdr23_math_test)
add_test(NAME dxv_hdr23_math COMMAND dxv_hdr23_math_test)
set_tests_properties(dxv_hdr23_math PROPERTIES TIMEOUT 60)

add_executable(dxv_hdr23_saturate_test dxv_hdr23_saturate_test.cpp $<TARGET_OBJECTS:swg_test_no_error_dialogs>)
target_link_libraries(dxv_hdr23_saturate_test PRIVATE swg_d3d9_hdr_census)
swg_target_warnings(dxv_hdr23_saturate_test)
add_test(NAME dxv_hdr23_saturate COMMAND dxv_hdr23_saturate_test)
set_tests_properties(dxv_hdr23_saturate PROPERTIES TIMEOUT 60)

if(TARGET swg_hlsl_inprocess AND TARGET swg_d3d9_shader_cache)
    add_executable(dxv_hdr23_shaders_test dxv_hdr23_shaders_test.cpp $<TARGET_OBJECTS:swg_test_no_error_dialogs>)
    target_link_libraries(dxv_hdr23_shaders_test PRIVATE swg_hlsl_inprocess swg_d3d9_shader_cache)
    target_include_directories(dxv_hdr23_shaders_test PRIVATE ${CMAKE_SOURCE_DIR}/src/client/graphics/Direct3d9)
    swg_target_warnings(dxv_hdr23_shaders_test)
    add_test(NAME dxv_hdr23_shaders COMMAND dxv_hdr23_shaders_test --source "${CMAKE_SOURCE_DIR}/src/client/graphics/Direct3d9")
    set_tests_properties(dxv_hdr23_shaders PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endif()

find_program(SWG_HDR23_WINDOWS_POWERSHELL powershell.exe)
if(SWG_HDR23_WINDOWS_POWERSHELL)
    add_test(NAME dxv_hdr23_regen COMMAND "${SWG_HDR23_WINDOWS_POWERSHELL}" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File
                                          "${CMAKE_SOURCE_DIR}/scripts/build/Regen-HdrShaders.ps1" -Check)
    set_tests_properties(dxv_hdr23_regen PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endif()

if(TARGET recon_s207_r)
    # the stand-in for DXVK's d3d9.dll: forwards Direct3DCreate9(Ex) to the mock of the program that loaded the plugin
    add_library(dxv_hdr23_fake_dxvk SHARED fake_dxvk_d3d9.cpp)
    swg_target_warnings(dxv_hdr23_fake_dxvk)

    add_executable(dxv_hdr23_mock_test dxv_hdr23_mock_test.cpp ${CMAKE_SOURCE_DIR}/tests/graphics/mock_d3d9.cpp $<TARGET_OBJECTS:swg_test_no_error_dialogs>)
    target_link_libraries(dxv_hdr23_mock_test PRIVATE swg_client_graphics swg_client_graphics_standins d3d9 ddraw dxguid)
    target_include_directories(dxv_hdr23_mock_test PRIVATE ${CMAKE_SOURCE_DIR}/tests/graphics ${CMAKE_SOURCE_DIR}/src/client/graphics/Direct3d9)
    add_dependencies(dxv_hdr23_mock_test recon_s207_r dxv_hdr23_fake_dxvk)
    swg_target_warnings(dxv_hdr23_mock_test)
    target_compile_options(dxv_hdr23_mock_test PRIVATE /wd4100 /wd4505)
    add_test(NAME dxv_hdr23_mock COMMAND dxv_hdr23_mock_test --recon "$<TARGET_FILE:recon_s207_r>" --fake-dxvk "$<TARGET_FILE:dxv_hdr23_fake_dxvk>"
                                         --work "${CMAKE_BINARY_DIR}/dxv_hdr23_work/mock")
    set_tests_properties(dxv_hdr23_mock PROPERTIES TIMEOUT 300)
endif()
