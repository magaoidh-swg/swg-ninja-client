# Tests of the build system.  One ctest regex selects them all:  ^w64a_01_
#   w64a_01_presets               CMakePresets.json: x86-debug / x86-release and x64-debug / x64-release (build\<preset>, Ninja, SWG_ARCH per preset)
#   w64a_01_arch_gate             cmake/SwgArchGate.cmake: x86 and x64 accepted, ARM / other pointer sizes / a preset that does not match the compiler refused
#                                 with a clear message; this tree's cache holds its SWG_ARCH
# Both run in an x86 build as well as in an x64 one (they drive cmake, no C++).
get_filename_component(SWG_W64A01_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_test(NAME w64a_01_presets COMMAND "${CMAKE_COMMAND}" "-DPRESETS=${SWG_W64A01_ROOT}/CMakePresets.json" -P "${CMAKE_CURRENT_SOURCE_DIR}/check_presets.cmake")
add_test(NAME w64a_01_arch_gate COMMAND "${CMAKE_COMMAND}" "-DGATE=${SWG_W64A01_ROOT}/cmake/SwgArchGate.cmake" "-DCASE=${CMAKE_CURRENT_SOURCE_DIR}/gate_case.cmake"
         "-DCACHE=${CMAKE_BINARY_DIR}/CMakeCache.txt" -P "${CMAKE_CURRENT_SOURCE_DIR}/check_arch_gate.cmake")
set_tests_properties(w64a_01_presets w64a_01_arch_gate PROPERTIES TIMEOUT 120)
