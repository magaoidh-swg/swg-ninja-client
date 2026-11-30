# Tests of the Direct3D 9Ex device and the flip model presentation of recon_s207_r.dll ([ClientImprovements] d3d9Ex).
# Every test is named w31_03_* (ctest -R ^w31_03_).
#
#   w31_03_d3d9ex_mock_test        the Direct3D 9Ex path against the tracing Direct3D 9Ex mock of tests/graphics (which keeps the 9Ex rules: no D3DPOOL_MANAGED,
#                                  no lock of a D3DPOOL_DEFAULT texture, no lockable back buffer or rectangles with D3DSWAPEFFECT_FLIPEX): CreateDeviceEx with
#                                  the flip model (and its fallbacks), textures / buffers without D3DPOOL_MANAGED keeping their contents, ResetEx for every
#                                  reset, the refused / lost mode switches that keep the mode that works, the Present results (occluded, mode changed, hung,
#                                  lost, removed), the display mode change, back buffer screen shots, the render target copy, the hardware cursor; the v1.0
#                                  Fatal with the key off.  No window is shown (the plugin's window imports are faked).
if(TARGET recon_s207_r)
    add_executable(w31_03_d3d9ex_mock_test w31_03_d3d9ex_mock_test.cpp ${CMAKE_SOURCE_DIR}/tests/graphics/mock_d3d9.cpp)
    target_link_libraries(w31_03_d3d9ex_mock_test PRIVATE swg_client_graphics swg_client_graphics_standins d3d9 ddraw dxguid)
    target_include_directories(w31_03_d3d9ex_mock_test PRIVATE ${CMAKE_SOURCE_DIR}/tests/graphics ${CMAKE_SOURCE_DIR}/src/client/graphics/Direct3d9)
    add_dependencies(w31_03_d3d9ex_mock_test recon_s207_r)
    swg_target_warnings(w31_03_d3d9ex_mock_test)
    target_compile_options(w31_03_d3d9ex_mock_test PRIVATE /wd4100 /wd4505)
    add_test(NAME w31_03_d3d9ex_mock_test COMMAND w31_03_d3d9ex_mock_test --recon "$<TARGET_FILE:recon_s207_r>")
    set_tests_properties(w31_03_d3d9ex_mock_test PROPERTIES TIMEOUT 300)
endif()
