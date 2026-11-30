# ShipHlslHelper.cmake -- puts the x86 tree's hlslHelper.exe beside the x64 SwgClient_r.exe.
#
#   cmake "-DCANDIDATES=<helper>|<helper>|..." -DDESTINATION=<x64 bin directory> -P ShipHlslHelper.cmake
#
# With [ClientImprovements] hlslInProcess=0 the x64 plugin compiles the install's HLSL vertex programs through the 32-bit helper (src/tools/hlslHelper; the x64 process cannot load the original
# s207_r.dll) and looks for it next to the exe (Direct3d9Support.cpp, SWG_HLSL_HELPER_EXE names another).  Only the x86 tree builds it, so the x64 tree copies
# the first candidate that exists (SWG_HLSL_HELPER_EXE, then build\x86-<config>, then build\x86-release of the same checkout) when it differs from the copy in
# DESTINATION.  The executable links its C runtime statically and imports only KERNEL32.dll: the file alone is what ships.  Without an x86 build nothing is
# copied (a line says so): the x64 tree builds on its own, and a client whose shader cache is prewarmed (hlslHelper --prewarm) runs without the helper.
if(NOT DESTINATION)
    message(FATAL_ERROR "usage: cmake \"-DCANDIDATES=<a>|<b>\" -DDESTINATION=<dir> -P ShipHlslHelper.cmake")
endif()
string(REPLACE "|" ";" candidates "${CANDIDATES}")
foreach(candidate IN LISTS candidates)
    if(candidate AND EXISTS "${candidate}" AND NOT IS_DIRECTORY "${candidate}")
        file(MAKE_DIRECTORY "${DESTINATION}")
        execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${candidate}" "${DESTINATION}/hlslHelper.exe" RESULT_VARIABLE rc)
        if(NOT rc EQUAL 0)
            message(FATAL_ERROR "could not copy ${candidate} to ${DESTINATION}/hlslHelper.exe (${rc})")
        endif()
        return()
    endif()
endforeach()
message(STATUS "hlslHelper.exe not shipped into ${DESTINATION}: no x86 build of it (${CANDIDATES}); build it with scripts\\build\\Build-HlslHelper.ps1 "
               "or set SWG_HLSL_HELPER_EXE -- the x64 client needs it only with [ClientImprovements] hlslInProcess=0")
