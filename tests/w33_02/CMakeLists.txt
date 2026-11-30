# Lower input latency: fewer frames queued ahead of the screen ([ClientImprovements] maxFrameLatency: the Direct3D 9Ex device's
# IDirect3DDevice9Ex::SetMaximumFrameLatency).  Every test is named w33_02_* (ctest -R ^w33_02_).
#
#   w33_02_d3d9ex_mock_test      the w33_02_* scenarios of tests/w31_03 w31_03_d3d9ex_mock_test (the tracing Direct3D 9Ex mock): SetMaximumFrameLatency after
#                                CreateDeviceEx and every ResetEx with the key's value (1 by default, clamped to 1 .. 16), none with maxFrameLatency=0 / a negative
#                                value / d3d9Ex=0 / enabled=0, a refused call is reported and changes nothing else; the frame latency probe (SWG_FRAME_LATENCY_PROBE).
if(TARGET w31_03_d3d9ex_mock_test)
    add_test(NAME w33_02_d3d9ex_mock_test COMMAND w31_03_d3d9ex_mock_test --recon "$<TARGET_FILE:recon_s207_r>" --only w33_02_)
    set_tests_properties(w33_02_d3d9ex_mock_test PROPERTIES TIMEOUT 300)
endif()
