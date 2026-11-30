# swg_third_party_dpvs: the reconstruction of dpvs.dll (Hybrid dPVS 4.8.24), the database part.
# It defines the DPVS:: entry points of src/client/graphics/dpvs/DPVS.h itself.  There is no 64-bit dpvs.dll, so the bridge swg_client_dpvs (and its
# second copy swg_client_dpvs_recon) is built over it.
# Integrated from the top-level CMakeLists.txt: add_subdirectory(src/third_party/dpvs) (before src/client: swg_client_dpvs_recon links it).
cmake_minimum_required(VERSION 3.16)

# built on x86 (the reference: the structures follow the original's 32-bit layouts, the tests compare the library's memory with the dll's) and on
# x64 (the same code with natural layouts; the x64 replay of the traces must give the digests the x86 build recorded).
# occlusion culling (Camera::setParameters flag 2) reconstructed; the coverage buffer and the occluder state have typed layouts (DpvsOcclusion.h
# the original's on x86, whole pointers on x64), so the x64 build runs the world traces with occlusion culling too.
# MeshModel slot 7, the mesh occluders' silhouette (DpvsMeshSilhouette.cpp; the mesh cache's silhouette blocks in DpvsModel.cpp), the last function
# of the library the client reaches.

add_library(swg_third_party_dpvs STATIC
    DpvsCamera.cpp
    DpvsCell.cpp
    DpvsCoverage.cpp
    DpvsCoverageRaster.cpp
    DpvsCoverageTest.cpp
    DpvsDatabase.cpp
    DpvsLibrary.cpp
    DpvsMath.cpp
    DpvsMemory.cpp
    DpvsMeshSilhouette.cpp
    DpvsModel.cpp
    DpvsObject.cpp
    DpvsObjectQuery.cpp
    DpvsEmit.cpp
    DpvsGeometry.cpp
    DpvsOccluders.cpp
    DpvsOcclusionQuery.cpp
    DpvsPortal.cpp
    DpvsPublic.cpp
    DpvsQuery.cpp
    DpvsSilhouette.cpp
    DpvsTraversal.cpp)
target_include_directories(swg_third_party_dpvs PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../../client/graphics/dpvs)
target_compile_features(swg_third_party_dpvs PUBLIC cxx_std_17)
target_compile_definitions(swg_third_party_dpvs PRIVATE NOMINMAX)
if(MSVC)
    target_compile_options(swg_third_party_dpvs PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
