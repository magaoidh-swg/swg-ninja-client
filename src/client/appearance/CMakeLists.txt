# swg_client_appearance -- a second, independent set of loaders for the static appearance files (apt/msh/lod/cmp, sht/eft, dds header, vsh/psh).
# They live in namespace swg_empirical and under the include prefix "empirical/" so that they cannot clash with sharedObject, sharedCollision or the
# shader library.  The loaders the client uses are in src/client/object (MeshAppearanceTemplate, DetailAppearanceTemplate, ComponentAppearanceTemplate)
# and src/client/graphics/shaderPrimitiveSet.  Never link this library into the exe.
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
