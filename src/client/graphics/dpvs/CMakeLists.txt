# swg_client_dpvs -- the Hybrid dPVS (dpvs.dll) bridge.  The original client imports 46 distinct entry points from DPVS.DLL.  The original third-party dpvs.dll from the client directory is a RUNTIME dependency
# like Mss32.dll: nothing of it is copied into the repository.  The C++ interface (DPVS.h) is compiled against an import library generated at
# build time from dpvs_exports.def (all 140 exports of the original dll) and delay-loaded, so a process can LoadLibrary the dll from the
# client directory before the first DPVS call (DpvsBridge::load).
#
# Integrate from src/client/CMakeLists.txt: add_subdirectory(graphics/dpvs)
cmake_minimum_required(VERSION 3.16)

set(DPVS_IMPORT_LIB "${CMAKE_CURRENT_BINARY_DIR}/dpvs_import.lib")
add_custom_command(OUTPUT "${DPVS_IMPORT_LIB}"
    COMMAND "${CMAKE_AR}" /nologo /machine:x86 "/def:${CMAKE_CURRENT_SOURCE_DIR}/dpvs_exports.def" "/out:${DPVS_IMPORT_LIB}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/dpvs_exports.def"
    COMMENT "Generating the dpvs.dll import library"
    VERBATIM)
add_custom_target(swg_client_dpvs_importlib DEPENDS "${DPVS_IMPORT_LIB}")

add_library(swg_client_dpvs STATIC DpvsBridge.cpp)
add_dependencies(swg_client_dpvs swg_client_dpvs_importlib)
target_include_directories(swg_client_dpvs PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_dpvs PUBLIC "${DPVS_IMPORT_LIB}" delayimp swg_shared_foundation_core)
target_link_options(swg_client_dpvs PUBLIC /DELAYLOAD:dpvs.dll)
target_compile_features(swg_client_dpvs PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_dpvs PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
