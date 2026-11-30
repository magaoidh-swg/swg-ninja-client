# The graphics plugin ABI on x86 and x64 (ctest -R ^w64c_02_).
#   w64c_02_abi_names_test       the exe's export names (src/client/graphics/ClientGraphics/DllExportNames.h): the x86 set is the original's, the x64 set
#                                declares the same functions (undecorated), this host, SwgClient_r.exe and recon_s207_r.dll use this architecture's
#                                set; x64: the exe's x87 control word export.  No device, no window.
# Builds and runs on x86 and on x64.
if(NOT TARGET swg_client_graphics OR NOT TARGET swg_client_graphics_standins)
    return()
endif()

add_executable(w64c_02_abi_names_test w64c_02_abi_names_test.cpp)
target_link_libraries(w64c_02_abi_names_test PRIVATE swg_client_graphics swg_client_graphics_standins dbghelp)
target_include_directories(w64c_02_abi_names_test PRIVATE ${CMAKE_SOURCE_DIR}/src/client/graphics/ClientGraphics ${CMAKE_SOURCE_DIR}/src/shared/foundation)
swg_target_warnings(w64c_02_abi_names_test)
set(SWG_W64C02_NAMES_ARGS "")
if(TARGET SwgClient)
    list(APPEND SWG_W64C02_NAMES_ARGS --exe "$<TARGET_FILE:SwgClient>")
endif()
if(TARGET recon_s207_r)
    list(APPEND SWG_W64C02_NAMES_ARGS --plugin "$<TARGET_FILE:recon_s207_r>")
endif()
add_test(NAME w64c_02_abi_names_test COMMAND w64c_02_abi_names_test ${SWG_W64C02_NAMES_ARGS})
set_tests_properties(w64c_02_abi_names_test PROPERTIES TIMEOUT 120)
