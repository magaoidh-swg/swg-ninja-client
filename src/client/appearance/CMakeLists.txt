# swg_client_appearance -- the EMPIRICAL static-asset loaders (apt/msh/lod/cmp, sht/eft, dds header, vsh/psh), built from the retail files alone
# (no binary reconstruction).  Since client-object-appearances they live in namespace swg_empirical and under the include prefix
# "empirical/" so they can no longer clash with sharedObject / sharedCollision / the shader package, and are kept ONLY as the independent test oracle
# for the real reconstructions in src/client/object (MeshAppearanceTemplate, DetailAppearanceTemplate, ComponentAppearanceTemplate) and
# src/client/graphics/shaderPrimitiveSet.  Never link this library into the exe.
# Pure data loaders (no D3D); depend on swg_shared_file (Iff) and swg_shared_math (Vector/Sphere/AxialBox/Transform/IndexedTriangleList).
add_library(swg_client_appearance STATIC
    empirical/AppearanceCommon.cpp
    empirical/AppearanceTemplate.cpp
    empirical/MeshAppearanceTemplate.cpp
    empirical/ShaderTemplate.cpp
    empirical/DetailAppearanceTemplate.cpp
    empirical/TextureAndProgram.cpp
    empirical/AppearanceSummary.cpp)
# include root is this directory: consumers write #include "empirical/MeshAppearanceTemplate.h" and use namespace swg_empirical
target_include_directories(swg_client_appearance PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_appearance PUBLIC swg_shared_math swg_shared_file swg_shared_foundation)
target_compile_features(swg_client_appearance PUBLIC cxx_std_17)
swg_target_warnings(swg_client_appearance)
