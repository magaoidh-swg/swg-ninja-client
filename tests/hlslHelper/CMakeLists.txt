# The HLSL compiler helper's client library and the in-process compiler ([ClientImprovements] hlslInProcess).  Neither test needs a game installation.
#   w64c_03_protocol_test        the wire format, a frame over a real pipe, the client library against fake helpers (good, exits, wrong version,
#                                error, dies in the middle of a compile, include requests, macro / x87 / flag encoding), the ID3DXBuffer look-alike.
#   hlsl_inprocess_unit_test     HlslInProcess with the system's D3DCompiler_47.dll on a program written for the test: loading, the rewriting for D3DCompile,
#                                the include handler, the macros, error messages, the plugin's thunk.  No device.
get_filename_component(SWG_HLSL_TEST_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_hlsl_helper_client)
    message(STATUS "tests/hlslHelper: swg_hlsl_helper_client not configured -- skipped")
    return()
endif()

function(swg_hlsl_test_exe target source)
    add_executable(${target} ${source})
    target_link_libraries(${target} PRIVATE ${ARGN})
    target_include_directories(${target} PRIVATE ${SWG_HLSL_TEST_ROOT}/tests/foundation)
    target_compile_definitions(${target} PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
    swg_target_warnings(${target})
endfunction()

swg_hlsl_test_exe(w64c_03_protocol_test w64c_03_protocol_test.cpp swg_hlsl_helper_client)
add_test(NAME w64c_03_protocol_test COMMAND w64c_03_protocol_test)
set_tests_properties(w64c_03_protocol_test PROPERTIES TIMEOUT 300 LABELS unit)

if(TARGET swg_hlsl_inprocess)
    swg_hlsl_test_exe(hlsl_inprocess_unit_test hlsl_inprocess_unit_test.cpp swg_hlsl_inprocess)
    add_test(NAME hlsl_inprocess_unit_test COMMAND hlsl_inprocess_unit_test)
    set_tests_properties(hlsl_inprocess_unit_test PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77 LABELS unit)
endif()
