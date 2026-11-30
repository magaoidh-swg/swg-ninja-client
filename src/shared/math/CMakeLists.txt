# sharedMath (Vector, Transform, Quaternion, Plane, Sphere, AxialBox, Rectangle2d, Volume, colours,
# PaletteArgb(List), WaveForm, CompressedQuaternion, ...).
# Integrate from the top level with:
#     add_subdirectory(src/shared/random)
#     add_subdirectory(src/shared/math)       (both after add_subdirectory(src/shared))
# src/client/appearance (Vector/Sphere/AxialBox/Transform/IndexedTriangleList) and src/shared/terrain (RandomGenerator)
# use these classes directly; IndexedTriangleList.h is a data-only header (its functions are UNIMPLEMENTED).
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_file OR NOT TARGET swg_shared_config OR NOT TARGET swg_shared_debug OR NOT TARGET swg_shared_foundation)
    message(FATAL_ERROR "src/shared/math needs swg_shared_foundation/file/config/debug: add_subdirectory(src/shared) first")
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()

if(NOT TARGET swg_shared_math)
    add_library(swg_shared_math STATIC
        MathCommon.cpp
        Vector.cpp
        Transform.cpp
        SseMath.cpp
        Quaternion.cpp
        CompressedQuaternion.cpp
        CatmullRomSpline.cpp
        Plane.cpp
        Sphere.cpp
        AxialBox.cpp
        Rectangle2d.cpp
        Transform2d.cpp
        Volume.cpp
        Colors.cpp
        PaletteArgb.cpp
        PaletteArgbList.cpp
        WaveForm.cpp
        PositionVertexIndexer.cpp
        IndexedTriangleList.cpp
        ShapeUtils.cpp
        ShapeFrames.cpp
        PolySolver.cpp
        RangeLoop.cpp
        SetupSharedMath.cpp)
    target_include_directories(swg_shared_math PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_math PUBLIC swg_shared_random swg_shared_foundation_core swg_shared_file swg_shared_foundation swg_shared_config swg_shared_debug)
    target_compile_features(swg_shared_math PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_math PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
    endif()
    # the x87 sequences of Transform.cpp / PolySolver.cpp on x64 (ml64, cmake/SwgX87Asm.cmake; nothing on x86)
    swg_target_x87_asm(swg_shared_math MathX87_x64.asm)
endif()
