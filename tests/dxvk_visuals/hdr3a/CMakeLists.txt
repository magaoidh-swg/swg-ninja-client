# The HDR measurement's pixel program census: how far the scene's pixels can go above 1.0 when nothing clamps them depends on the programs that write
# them.  ctest -R "^dxv_hdr3a_".
#   dxv_hdr3a_census   no device: the pixel program census (HdrShaderCensus.h: _sat on the output, the range analysis) on hand-made streams
if(TARGET swg_d3d9_hdr_census)
    add_executable(dxv_hdr3a_census_test dxv_hdr3a_census_test.cpp)
    target_link_libraries(dxv_hdr3a_census_test PRIVATE swg_d3d9_hdr_census)
    swg_target_warnings(dxv_hdr3a_census_test)
    add_test(NAME dxv_hdr3a_census COMMAND dxv_hdr3a_census_test)
    set_tests_properties(dxv_hdr3a_census PROPERTIES TIMEOUT 60)
endif()
