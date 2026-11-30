// TerrainModificationHelper.cpp -- see TerrainModificationHelper.h (also for the boundary slots).
#include "TerrainModificationHelper.h"

#include "X87Precision.h"

#include <cfloat>
#include <cmath>
#include <utility>

#if defined(_MSC_VER) && defined(_M_X64)
// x64 only: the x87 sequence of rotateTransform2d as an ml64 routine (TerrainX87_x64.asm); the last argument is the x87 control word
extern "C" void swg_terrain_rotate_transform2d(float *transform, float angle, unsigned controlWord);
#endif

namespace swg { namespace terrain {

namespace {

inline double asDouble(float v) { return static_cast<double>(v); }
inline float asFloat(double v) { return static_cast<float>(v); }

// the min / max compare-and-store pairs of the extent expanders (`fcomp [e]; test ah, 5; jp skip; fst [e]` -- a value is stored when it is smaller than the minimum, `fcom [e];
// test ah, 0x41; jne skip` -- when it is larger than the maximum; the comparison sees the register value, the store rounds it to a float)
void expandPoint(float (&e)[4], double x, double z)
{
    if (x < asDouble(e[0])) e[0] = asFloat(x);
    if (z < asDouble(e[1])) e[1] = asFloat(z);
    if (asDouble(e[2]) < x) e[2] = asFloat(x);
    if (asDouble(e[3]) < z) e[3] = asFloat(z);
}

// BoundaryRectangle::recalculate: the corners are ordered, the inner rectangle is the feathered inset
void prepareRectangle(Boundary &b)
{
    if (b.rect.x1 < b.rect.x0) std::swap(b.rect.x0, b.rect.x1);
    if (b.rect.z1 < b.rect.z0) std::swap(b.rect.z0, b.rect.z1);
    const X87::Rounder rd;
    const float w = b.rect.x1 - b.rect.x0, h = b.rect.z1 - b.rect.z0;
    const float m = (w <= h) ? w : h;
    const float feather = asFloat(rd(rd(asDouble(b.featherDistance) * asDouble(m)) * 0.5));
    b.innerRect.x0 = asFloat(rd(asDouble(b.rect.x0) + asDouble(feather)));
    b.innerRect.z0 = asFloat(rd(asDouble(b.rect.z0) + asDouble(feather)));
    b.innerRect.x1 = asFloat(rd(asDouble(b.rect.x1) - asDouble(feather)));
    b.innerRect.z1 = asFloat(rd(asDouble(b.rect.z1) - asDouble(feather)));
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the 2D transform

// m = m turned by `angle`.  The original loads sin and cos with fsin / fcos (extended precision results) and rounds only in the multiplies, subtractions and the stores
// so the sequence is reproduced instruction by instruction: float(m00 * cos - m01 * sin), float(m01 * cos + m00 * sin), float(m10 * cos - m11 * sin), float(m11 * cos + m10 * sin)
void rotateTransform2d(Transform2d &transform, float angle)
{
#if defined(_MSC_VER) && defined(_M_X64)
    // x64: the same instructions (TerrainX87_x64.asm) under the calling thread's software x87 word
    swg_terrain_rotate_transform2d(&transform.m00, angle, X87::controlWord());
#else
    const double s = std::sin(static_cast<double>(angle)), c = std::cos(static_cast<double>(angle));
    const float m00 = transform.m00, m01 = transform.m01, m10 = transform.m10, m11 = transform.m11;
    transform.m00 = asFloat(asDouble(m00) * c - asDouble(m01) * s);
    transform.m01 = asFloat(asDouble(m01) * c + asDouble(m00) * s);
    transform.m10 = asFloat(asDouble(m10) * c - asDouble(m11) * s);
    transform.m11 = asFloat(asDouble(m11) * c + asDouble(m10) * s);
#endif
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the boundary slots

Vec2 Boundary::getCenter() const
{
    Vec2 center;
    switch (kind)
    {
    case Circle:
        center.x = cx;
        center.z = cz;
        break;
    case Rectangle:                                          // (x1 - x0) * 0.5 + x0, (z1 - z0) * 0.5 + z0
    {
        const X87::Rounder rd;
        center.x = asFloat(rd(rd(asDouble(rect.x1) - asDouble(rect.x0)) * 0.5 + asDouble(rect.x0)));
        center.z = asFloat(rd(rd(asDouble(rect.z1) - asDouble(rect.z0)) * 0.5 + asDouble(rect.z0)));
        break;
    }
    default:                                                 // polygons: the centre of the point extent (the helper never asks)
        center.x = (rect.x0 + rect.x1) * 0.5f;
        center.z = (rect.z0 + rect.z1) * 0.5f;
        break;
    }
    return center;
}

void Boundary::moveBy(const Vec2 &delta)
{
    const X87::Rounder rd;
    switch (kind)
    {
    case Circle:                                             // centre += delta (fld delta; fadd centre; fstp)
        cx = asFloat(rd(asDouble(delta.x) + asDouble(cx)));
        cz = asFloat(rd(asDouble(delta.z) + asDouble(cz)));
        break;
    case Rectangle:                                          // both corners += delta, then prepareRectangle
        rect.x0 = asFloat(rd(asDouble(delta.x) + asDouble(rect.x0)));
        rect.z0 = asFloat(rd(asDouble(delta.z) + asDouble(rect.z0)));
        rect.x1 = asFloat(rd(asDouble(delta.x) + asDouble(rect.x1)));
        rect.z1 = asFloat(rd(asDouble(delta.z) + asDouble(rect.z1)));
        prepareRectangle(*this);
        break;
    default:                                                 // the polygon slots are not reached by the helper
        break;
    }
}

void Boundary::setCenter(const Vec2 &center)
{
    switch (kind)
    {
    case Circle:                                             // delta = center - getCenter, moveBy(delta)
    {
        const X87::Rounder rd;
        const Vec2 current = getCenter();
        Vec2 delta;
        delta.z = asFloat(rd(asDouble(center.z) - asDouble(current.z)));
        delta.x = asFloat(rd(asDouble(center.x) - asDouble(current.x)));
        moveBy(delta);
        break;
    }
    case Rectangle:                                          // the rotation flag, the transform's translation
        rotated = true;
        xform.tx = center.x;
        xform.ty = center.z;
        break;
    default:
        break;
    }
}

void Boundary::setRotation(float angle)
{
    if (kind != Rectangle)                                   // circle and polygons, ret 4
        return;
    rotated = true;
    xform.m01 = 0.0f;
    xform.m10 = 0.0f;
    xform.m00 = 1.0f;
    xform.m11 = 1.0f;
    rotateTransform2d(xform, angle);
}

void Boundary::expandExtent(float (&e)[4]) const
{
    const X87::Rounder rd;
    switch (kind)
    {
    case Circle:                                             // (cx - r, cz - r), (cx + r, cz + r)
        expandPoint(e, rd(asDouble(cx) - asDouble(radius)), rd(asDouble(cz) - asDouble(radius)));
        expandPoint(e, rd(asDouble(cx) + asDouble(radius)), rd(asDouble(cz) + asDouble(radius)));
        break;
    case Rectangle:
        if (!rotated)                                        // the two corners
        {
            expandPoint(e, asDouble(rect.x0), asDouble(rect.z0));
            expandPoint(e, asDouble(rect.x1), asDouble(rect.z1));
        }
        else
        {
            // the rectangle turned about its translation point is bounded by the circle through its corners
            const Vec2 c = getCenter();
            const float a = asFloat(rd(asDouble(rect.x0) - asDouble(c.x)));                                 // stored as a float
            const double d0 = rd(asDouble(rect.z0) - asDouble(c.z));                                  // stays in the register
            const float b = asFloat(rd(asDouble(rect.x1) - asDouble(c.x)));                                 // stored as a float
            const double d1 = rd(asDouble(rect.z1) - asDouble(c.z));
            const X87::Ext e1 = rd.sqrt(rd.e(rd(rd(d1 * d1) + rd(asDouble(b) * asDouble(b)))));
            const float r1 = asFloat(e1.v);
            const X87::Ext e0 = rd.sqrt(rd.e(rd(rd(d0 * d0) + rd(asDouble(a) * asDouble(a)))));
            const float r0 = asFloat(e0.v);
            const float radius2 = (e0.v < asDouble(r1)) ? r1 : r0;                              // the larger of the two; the unrounded e0 is compared with the stored r1, and r0 wins a tie
            const double lowZ = rd(asDouble(xform.ty) - asDouble(radius2));
            const double lowX = rd(asDouble(xform.tx) - asDouble(radius2));
            expandPoint(e, lowX, lowZ);
            const double highZ = rd(asDouble(xform.ty) + asDouble(radius2));
            const double highX = rd(asDouble(xform.tx) + asDouble(radius2));
            expandPoint(e, highX, highZ);
        }
        break;
    default:                                                 // the extent of the points
    {
        float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
        for (size_t i = 0; i < points.size(); ++i)
        {
            if (points[i].x < lo[0]) lo[0] = points[i].x;
            if (points[i].z < lo[1]) lo[1] = points[i].z;
            if (hi[0] < points[i].x) hi[0] = points[i].x;
            if (hi[1] < points[i].z) hi[1] = points[i].z;
        }
        if (kind == Polyline)
        {
            lo[0] -= width;
            lo[1] -= width;
            hi[0] += width;
            hi[1] += width;
        }
        expandPoint(e, asDouble(lo[0]), asDouble(lo[1]));
        expandPoint(e, asDouble(hi[0]), asDouble(hi[1]));
        break;
    }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the layer

void Layer::calculateExtent()
{
    useExtent = false;                                       // +0x52
    if (invertBoundaries)                                    // +0x50: nothing else happens (the old rectangle stays)
        return;
    float e[4] = {FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX};     // +0x54 / +0x58 = 0x7f7fffff, +0x5c / +0x60 = 0xff7fffff
    for (size_t i = 0; i < boundaries.size(); ++i)
        if (boundaries[i].hdr.active)
        {
            useExtent = true;
            boundaries[i].expandExtent(e);
        }
    extent.x0 = e[0];
    extent.z0 = e[1];
    extent.x1 = e[2];
    extent.z1 = e[3];
    for (size_t i = 0; i < children.size(); ++i)
        if (children[i]->hdr.active)
            children[i]->calculateExtent();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// TerrainModificationHelper

void TerrainModificationHelper::setHeight(Layer &layer, float height)
{
    layer.modificationHeight = height;
    for (size_t i = 0; i < layer.affectors.size(); ++i)
        if (layer.affectors[i].hdr.active && layer.affectors[i].kind == Affector::HeightConstant)
            layer.affectors[i].height = height;
    for (size_t i = 0; i < layer.children.size(); ++i)
        if (layer.children[i]->hdr.active)
            setHeight(*layer.children[i], height);
}

void TerrainModificationHelper::setPosition(Layer &layer, const Vec2 &position)
{
    for (size_t i = 0; i < layer.boundaries.size(); ++i)
        if (layer.boundaries[i].hdr.active)
            layer.boundaries[i].setCenter(position);
    for (size_t i = 0; i < layer.children.size(); ++i)
        if (layer.children[i]->hdr.active)
            setPosition(*layer.children[i], position);
}

void TerrainModificationHelper::setRotation(Layer &layer, float angle)
{
    for (size_t i = 0; i < layer.boundaries.size(); ++i)
        if (layer.boundaries[i].hdr.active)
            layer.boundaries[i].setRotation(angle);
    for (size_t i = 0; i < layer.children.size(); ++i)
        if (layer.children[i]->hdr.active)
            setRotation(*layer.children[i], angle);
}

}} // namespace swg::terrain
