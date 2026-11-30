# SwgArch.cmake -- the target architecture of a build tree.
# Included by the top-level CMakeLists.txt right after project().
#
# The x86 presets remain for one target, hlslHelper.exe (the 32-bit HLSL compiler helper, scripts\build\Build-HlslHelper.ps1); the client and the tests are
# x64 only.  The x86-only mechanism (cmake/SwgX86Only.cmake) went with the x86 build.
include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/SwgArchGate.cmake")

swg_arch_resolve("${CMAKE_SIZEOF_VOID_P}" "${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}" "${SWG_ARCH}" _swg_arch)
set(SWG_ARCH "${_swg_arch}" CACHE STRING "Target architecture of this build tree: x86 (the reference build) or x64 (derived from the compiler)" FORCE)
set_property(CACHE SWG_ARCH PROPERTY STRINGS x86 x64)
unset(_swg_arch)
message(STATUS "SWG_ARCH: ${SWG_ARCH} (${CMAKE_SIZEOF_VOID_P}-byte pointers, compiler architecture ${CMAKE_CXX_COMPILER_ARCHITECTURE_ID})")

# ml64 (ASM_MASM) on x64 and swg_target_x87_asm, the x64 x87 routines of the libraries (nothing on x86)
include("${CMAKE_CURRENT_LIST_DIR}/SwgX87Asm.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/SwgClientX87.cmake")   # swg_use_client_x87
