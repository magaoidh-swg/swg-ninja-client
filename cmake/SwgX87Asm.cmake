# SwgX87Asm.cmake -- the ml64 x87 routines of the x64 build.
# Included by cmake/SwgArch.cmake (top-level scope: enable_language must run in the directory common to every target that uses the language).
#
# MSVC has no inline assembly on x64.  The x87 instruction sequences of the shared libraries (fsin / fcos / fpatan / fyl2x / f2xm1 / fscale ... under the
# x87 control word) are therefore ml64 routines on x64: one .asm per library, named <Name>_x64.asm, beside the C++ that calls them.  The x86 build keeps
# its inline assembly and never assembles these files, so the x86 tree (configure, sources, flags) is unchanged.
#
#   swg_target_x87_asm(<target> <file.asm...>)
#       x64: the files are assembled by ml64 in the OBJECT library <target>_x87asm (only CMake's default ml64 flags: the C++ options of <target>, /W4 /utf-8
#            ..., are not ml64 options) and its objects become part of <target>.
#       x86: nothing.
include_guard(GLOBAL)

if(SWG_ARCH STREQUAL "x64")
    enable_language(ASM_MASM)
endif()

function(swg_target_x87_asm target)
    if(NOT TARGET ${target})
        message(FATAL_ERROR "swg_target_x87_asm: ${target} is not a target")
    endif()
    if(SWG_ARCH STREQUAL "x64")
        add_library(${target}_x87asm OBJECT ${ARGN})
        target_sources(${target} PRIVATE $<TARGET_OBJECTS:${target}_x87asm>)
    endif()
endfunction()
