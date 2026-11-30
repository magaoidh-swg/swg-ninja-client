# The layout assert macros (src/shared/foundation/LayoutAssert.h).
#   w64a_02_macros      the two macros compiled (cl /Zs) by this tree's compiler and, when it is there, by its sibling for the other
#                       architecture: SWG_ORIGINAL_LAYOUT fails on x86 only, SWG_PORTABLE_LAYOUT everywhere, both are a static_assert in
#                       every scope
# The test runs in an x86 build as well as in an x64 one (python and the compiler, no test executable).
get_filename_component(SWG_W64A02_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(EXISTS "${SWG_PYTHON}")   # the one Python of the tests (cmake/SwgInstall.cmake)
    set(SWG_W64A02_PYTHON "${SWG_PYTHON}")
endif()

if(SWG_W64A02_PYTHON)
    # the compiler's INCLUDE of the configure (the dev environment of Enter-DevEnv.ps1), so the test does not depend on the shell ctest runs in
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/include_env.txt" "$ENV{INCLUDE}")
    add_test(NAME w64a_02_macros COMMAND "${SWG_W64A02_PYTHON}" -I "${CMAKE_CURRENT_SOURCE_DIR}/check_macros.py"
             --cl "${CMAKE_CXX_COMPILER}" --include-file "${CMAKE_CURRENT_BINARY_DIR}/include_env.txt"
             --header-dir "${SWG_W64A02_ROOT}/src/shared/foundation" --work "${CMAKE_CURRENT_BINARY_DIR}/macro_cases")
    set_tests_properties(w64a_02_macros PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
else()
    message(STATUS "tests/layoutAsserts: no python found; the layout assert check is not registered")
endif()
