# swg_client_dpvs -- the Hybrid dPVS (dpvs.dll) bridge.  The original client imports 46 distinct entry points from DPVS.DLL.  dpvs.dll is a
# 32-bit library and there is no x64 import library, so the bridge is built over the reconstruction of the library (src/third_party/dpvs,
# swg_third_party_dpvs); load() / initialize() report the library as present.  dpvs_exports.def lists the exports of the original dll.
#
# Integrate from src/client/CMakeLists.txt: add_subdirectory(graphics/dpvs)
cmake_minimum_required(VERSION 3.16)

# Never linked together with swg_client_dpvs_recon (both define the bridge; the reconstruction defines DPVS::).
add_library(swg_client_dpvs STATIC DpvsBridge.cpp DpvsTrace.cpp)
target_compile_definitions(swg_client_dpvs PRIVATE SWG_DPVS_RECONSTRUCTION)
target_link_libraries(swg_client_dpvs PUBLIC swg_third_party_dpvs swg_shared_foundation_core)
target_include_directories(swg_client_dpvs PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_dpvs PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_dpvs PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# the same bridge as a second library, for targets that link the reconstruction of the dll directly.  Never linked together with swg_client_dpvs (both define the bridge; the reconstruction defines DPVS::).
if(TARGET swg_third_party_dpvs)
    add_library(swg_client_dpvs_recon STATIC DpvsBridge.cpp DpvsTrace.cpp)
    target_compile_definitions(swg_client_dpvs_recon PRIVATE SWG_DPVS_RECONSTRUCTION)
    target_include_directories(swg_client_dpvs_recon PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_dpvs_recon PUBLIC swg_third_party_dpvs swg_shared_foundation_core)
    target_compile_features(swg_client_dpvs_recon PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_dpvs_recon PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
