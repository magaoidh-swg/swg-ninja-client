# sharedCollision extents (BaseExtent, Extent, ExtentList, Box/Cylinder/Component/Detail/Composite extents and
# the intersection / containment subset they call).
# Integrate from the top level with:
#     add_subdirectory(src/shared/collision)       (after src/shared, src/shared/foundation and src/shared/math)
# NOTE: the Shapes3d.h records (Line3d / Ray3d / Segment3d / Cylinder) and ShapeUtils belong to sharedMath in the original; if a
# sharedMath package later provides them, drop Shapes3d.h / the ShapeUtils part of Containment3d.* (same names).
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_math OR NOT TARGET swg_shared_foundation_core OR NOT TARGET swg_shared_file)
    message(FATAL_ERROR "src/shared/collision needs swg_shared_math, swg_shared_foundation_core and swg_shared_file: add_subdirectory(src/shared), src/shared/foundation and src/shared/math first")
endif()

if(NOT TARGET swg_shared_collision)
    add_library(swg_shared_collision STATIC
        BaseExtent.cpp
        Extent.cpp
        ExtentList.cpp
        BoxExtent.cpp
        CylinderExtent.cpp
        CompositeExtent.cpp
        ComponentExtent.cpp
        DetailExtent.cpp
        MultiShape.cpp
        SimpleExtent.cpp
        TriangleTests.cpp
        BoxTree.cpp
        ContactPoint.cpp
        CollisionMesh.cpp
        Bresenham.cpp
        CollisionBuckets.cpp
        SimpleCollisionMesh.cpp
        MeshExtent.cpp
        SetupSharedCollision.cpp
        Intersect3d.cpp
        Containment3d.cpp)
    target_include_directories(swg_shared_collision PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_collision PUBLIC swg_shared_math swg_shared_foundation_core swg_shared_file)
    # CollisionBuckets::build's improved path ([ClientImprovements] fastGroundLoad: the buckets' triangle tests on the shared workers)
    target_link_libraries(swg_shared_collision PUBLIC swg_shared_ground_load_work)
    target_compile_features(swg_shared_collision PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_collision PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
