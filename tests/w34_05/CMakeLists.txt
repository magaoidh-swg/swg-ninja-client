# The Direct3D 9Ex device: a 9Ex device for a client started while the display is gone ([ClientImprovements] d3d9ExRetryCreate) and the flip model's screen
# shot copy freed when it is no longer used.  Every test is named w34_05_* (ctest -R ^w34_05_).
#
#   w34_05_d3d9ex_mock_test       the w34_05_* scenarios of tests/w31_03 w31_03_d3d9ex_mock_test (the tracing Direct3D 9Ex mock): the retried device search on a new
#                                 object (gone object, waiting for the display, a transient refusal, giving up, the display never back, the key off / v1.0), the
#                                 screen shot copy freed at Alt+Enter and for a hidden window, made again on demand
if(TARGET w31_03_d3d9ex_mock_test)
    add_test(NAME w34_05_d3d9ex_mock_test COMMAND w31_03_d3d9ex_mock_test --recon "$<TARGET_FILE:recon_s207_r>" --only w34_05_)
    set_tests_properties(w34_05_d3d9ex_mock_test PROPERTIES TIMEOUT 300)
endif()
