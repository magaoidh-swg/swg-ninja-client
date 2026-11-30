# Tests of the Direct3D 9Ex device of recon_s207_r.dll and display mode changes -- S_PRESENT_MODE_CHANGED without a ResetEx when
# the swap chain's display mode did not change ([ClientImprovements] d3d9ExKeepSwapChain), the video memory without DirectDraw (d3d9ExNoDirectDraw: no ddraw.dll trim
# notification callback, the dxcore thread pool crash), the back buffer screen shot after a Present under the flip model, borderlessWindow=1 at the desktop's size.
# Every test is named w32_02_* (ctest -R ^w32_02_).
#
#   w32_02_d3d9ex_mock_test      the w32_02_* scenarios of tests/w31_03 w31_03_d3d9ex_mock_test (the tracing Direct3D 9Ex mock): S_PRESENT_MODE_CHANGED without
#                                and with a real change (desktop format, full screen mode), the key off (every one resets), no DirectDrawCreate on the 9Ex
#                                path and DirectDrawCreate with the key off / on the v1.0 path, the screen shot after a Present, full screen and back.
if(TARGET w31_03_d3d9ex_mock_test)
    add_test(NAME w32_02_d3d9ex_mock_test COMMAND w31_03_d3d9ex_mock_test --recon "$<TARGET_FILE:recon_s207_r>" --only w32_02_)
    set_tests_properties(w32_02_d3d9ex_mock_test PROPERTIES TIMEOUT 300)
endif()
