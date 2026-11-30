# SwgArchGate.cmake -- which target architectures the build accepts.
#
# The original client is a 32-bit x86 program.  The x86 build is the reference build and the x64 build is the port.  Anything else
# (ARM64, a 16-bit pointer, an unknown compiler) is refused.
#
# swg_arch_resolve(<pointer size> <compiler architecture id> <requested arch> <out var>)
#   <pointer size>             CMAKE_SIZEOF_VOID_P of the C++ compiler (4 or 8)
#   <compiler architecture id> CMAKE_CXX_COMPILER_ARCHITECTURE_ID (MSVC: "X86" or "x64"; empty: not checked)
#   <requested arch>           the SWG_ARCH value given by the preset or -DSWG_ARCH=... (empty: whatever the compiler targets)
#   <out var>                  set to "x86" or "x64"
# Stops the configure with FATAL_ERROR when the compiler targets neither x86 nor x64, or when it targets another architecture than the one
# requested (the x64 preset run in an x86 developer environment, or the reverse).
#
# Script safe: no project commands, so tests/w64a_01 drives it with cmake -P.
include_guard(GLOBAL)

function(swg_arch_resolve pointer_size arch_id requested out_var)
    if("${pointer_size}" STREQUAL "4")
        set(arch "x86")
        set(expected_id "X86")
    elseif("${pointer_size}" STREQUAL "8")
        set(arch "x64")
        set(expected_id "X64")
    else()
        message(FATAL_ERROR "SwgPreCU builds for x86 (the reference build) or x64 only, but the active C++ compiler has "
                            "'${pointer_size}'-byte pointers (architecture '${arch_id}').  Dot-source scripts\\setup\\Enter-DevEnv.ps1 -Arch x86 "
                            "(or -Arch x64) and configure with the matching preset (x86-release, x64-release, ...) in its own build directory.")
    endif()
    if(NOT "${arch_id}" STREQUAL "")
        string(TOUPPER "${arch_id}" id_upper)
        if(NOT id_upper STREQUAL expected_id)
            message(FATAL_ERROR "SwgPreCU builds for x86 or x64 only: the active C++ compiler targets '${arch_id}' "
                                "(${pointer_size}-byte pointers).  Dot-source scripts\\setup\\Enter-DevEnv.ps1 -Arch x86 (or -Arch x64) "
                                "and configure in a clean build directory.")
        endif()
    endif()
    if(NOT "${requested}" STREQUAL "" AND NOT "${requested}" STREQUAL "${arch}")
        if(NOT "${requested}" STREQUAL "x86" AND NOT "${requested}" STREQUAL "x64")
            message(FATAL_ERROR "SWG_ARCH='${requested}' is not an architecture of this project: use x86 or x64.")
        endif()
        message(FATAL_ERROR "SWG_ARCH=${requested} was requested (preset ${requested}-...), but the active C++ compiler targets ${arch}.  "
                            "Dot-source scripts\\setup\\Enter-DevEnv.ps1 -Arch ${requested} first (scripts\\build\\Configure.ps1 / Build.ps1 -Arch "
                            "${requested} do this), and use a build directory that was configured for ${requested} (build\\${requested}-release, "
                            "build\\${requested}-debug).")
    endif()
    set(${out_var} "${arch}" PARENT_SCOPE)
endfunction()
