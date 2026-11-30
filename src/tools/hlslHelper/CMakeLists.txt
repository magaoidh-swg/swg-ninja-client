# The HLSL compiler helper.  s207_r.dll (the original's 32-bit shader compiler) cannot load in an x64 process; hlslHelper.exe (x86, built by
# the x86 tree, shipped beside the x64 exe) runs its D3DXCompileShader on request through a named pipe.  The libraries are architecture neutral (the x64 plugin
# links swg_hlsl_helper_client); the executable exists in the x86 tree only.
add_library(swg_hlsl_protocol STATIC HlslProtocol.cpp)
target_include_directories(swg_hlsl_protocol PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
swg_target_warnings(swg_hlsl_protocol)

add_library(swg_hlsl_helper_client STATIC HlslHelperClient.cpp)
target_link_libraries(swg_hlsl_helper_client PUBLIC swg_hlsl_protocol swg_shader_assembler)
swg_target_warnings(swg_hlsl_helper_client)

# The HLSL compiler in the client process: a 64-bit D3DX9 / D3DCompiler dll of the system (HlslInProcess.h).
add_library(swg_hlsl_inprocess STATIC HlslInProcess.cpp)
target_link_libraries(swg_hlsl_inprocess PUBLIC swg_shader_assembler)
target_include_directories(swg_hlsl_inprocess PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
swg_target_warnings(swg_hlsl_inprocess)

add_library(swg_hlsl_program STATIC HlslProgram.cpp)
target_link_libraries(swg_hlsl_program PUBLIC swg_shader_assembler)
target_include_directories(swg_hlsl_program PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
swg_target_warnings(swg_hlsl_program)

if(TARGET swg_shared_file AND TARGET swg_shared_config AND TARGET swg_d3d9_shader_cache)
    add_library(swg_hlsl_corpus STATIC HlslCorpus.cpp)
    target_link_libraries(swg_hlsl_corpus PUBLIC swg_hlsl_program swg_d3d9_shader_cache swg_shared_file swg_shared_config)
    swg_target_warnings(swg_hlsl_corpus)
endif()

if(CMAKE_SIZEOF_VOID_P EQUAL 4 AND TARGET swg_hlsl_corpus AND TARGET swg_client_graphics AND TARGET swg_client_graphics_standins)
    add_executable(hlslHelper hlslHelperMain.cpp HlslCompilerHost.cpp)
    target_link_libraries(hlslHelper PRIVATE swg_hlsl_protocol swg_hlsl_corpus swg_client_graphics swg_client_graphics_standins swg_shared_file swg_shared_config)
    target_include_directories(hlslHelper PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(hlslHelper PRIVATE NOMINMAX)
    swg_target_warnings(hlslHelper)
endif()

# The x64 tree ships the x86 tree's helper beside its SwgClient_r.exe (ShipHlslHelper.cmake; SwgClient depends on this target).
# Checked at every build, so a later x86 build is picked up without a new configure.
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    string(TOLOWER "${CMAKE_BUILD_TYPE}" swg_ship_config)
    if(NOT swg_ship_config)
        set(swg_ship_config release)
    endif()
    set(swg_ship_candidates "")
    if(SWG_HLSL_HELPER_EXE)
        list(APPEND swg_ship_candidates "${SWG_HLSL_HELPER_EXE}")
    endif()
    list(APPEND swg_ship_candidates "${CMAKE_SOURCE_DIR}/build/x86-${swg_ship_config}/bin/hlslHelper.exe" "${CMAKE_SOURCE_DIR}/build/x86-release/bin/hlslHelper.exe")
    list(REMOVE_DUPLICATES swg_ship_candidates)
    string(REPLACE ";" "|" swg_ship_candidates "${swg_ship_candidates}")
    add_custom_target(swg_ship_hlsl_helper ALL
                      COMMAND "${CMAKE_COMMAND}" "-DCANDIDATES=${swg_ship_candidates}" "-DDESTINATION=${CMAKE_RUNTIME_OUTPUT_DIRECTORY}"
                              -P "${CMAKE_CURRENT_SOURCE_DIR}/ShipHlslHelper.cmake"
                      COMMENT "hlslHelper.exe (x86 tree) beside the x64 SwgClient_r.exe" VERBATIM)
endif()
