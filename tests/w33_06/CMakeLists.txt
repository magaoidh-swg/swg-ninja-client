# A sharp picture on scaled displays: a per monitor DPI aware client ([ClientImprovements] dpiAware, default 1; src/shared/foundation/DpiAwareness.h).
# Every test is named w33_06_* (ctest -R ^w33_06_).
#
#   w33_06_dpi_unit_test               DpiAwareness in this (unaware) process: the call chain of apply() through a recording Api (no call with the key off), the frame of
#                                      every DPI with the real AdjustWindowRectExForDpi (96 DPI = the v1.0 AdjustWindowRect), WM_GETDPISCALEDSIZE / WM_DPICHANGED keeping the
#                                      client area across 96 .. 192 DPI, the log line under a mocked 150 % scale.
cmake_minimum_required(VERSION 3.16)

add_executable(w33_06_dpi_unit_test w33_06_dpi_unit_test.cpp)
target_link_libraries(w33_06_dpi_unit_test PRIVATE swg_shared_foundation_core user32)
swg_target_warnings(w33_06_dpi_unit_test)
add_test(NAME w33_06_dpi_unit_test COMMAND w33_06_dpi_unit_test)
set_tests_properties(w33_06_dpi_unit_test PROPERTIES TIMEOUT 120)
