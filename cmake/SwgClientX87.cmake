# SwgClientX87.cmake -- swg_use_client_x87(<target>) for the client libraries whose files hold x87 inline assembly blocks.
# Included by cmake/SwgArch.cmake (global scope).
#
#   swg_use_client_x87(<target>)
#       x64: adds src/client/x87 (library swg_client_x87: ClientX87.h and the ml64 routines of ClientX87_x64.asm) when it is not defined yet and links the
#            target to it (PUBLIC: the headers that use ClientX87.h are included by the target's dependents).
#       x86: nothing (the files keep their inline assembly; tests that want the x86 copies of the blocks add src/client/x87 to their include path).
include_guard(GLOBAL)

get_filename_component(SWG_CLIENT_X87_DIR "${CMAKE_CURRENT_LIST_DIR}/../src/client/x87" ABSOLUTE CACHE)

function(swg_use_client_x87 target)
    if(NOT TARGET ${target})
        message(FATAL_ERROR "swg_use_client_x87: ${target} is not a target")
    endif()
    if(SWG_ARCH STREQUAL "x64")
        if(NOT TARGET swg_client_x87)
            add_subdirectory("${SWG_CLIENT_X87_DIR}" "${CMAKE_BINARY_DIR}/src_client_x87")
        endif()
        target_link_libraries(${target} PUBLIC swg_client_x87)
    endif()
endfunction()
