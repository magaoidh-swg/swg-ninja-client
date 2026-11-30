// VehicleHoverProbes.cpp -- see VehicleHoverProbes.h.  Transcribed from the assembly of statement by statement.
#include "VehicleHoverProbes.h"

#include "Appearance.h"
#include "BoxExtent.h"
#include "CollisionProperty.h"
#include "Footprint.h"
#include "Object.h"
#include "TerrainObject.h"
#include "Transform.h"
#include "Vector.h"
#include "VehicleHoverDynamics.h"
#include "X87Math.h"

#include <cmath>

using X87Math::d;
using X87Math::f;

namespace
{
    // fpatan: st(0) = atan2(st(1), st(0))
    double fpatan(double y, double x)
    {
#if defined(_M_IX86) && defined(_MSC_VER)
        double result;
        __asm {
            fld qword ptr [y]
            fld qword ptr [x]
            fpatan
            fstp qword ptr [result]
        }
        return result;
#else
        return std::atan2(y, x);
#endif
    }

    // atan2(-v.y, sqrt(v.z * v.z + v.x * v.x)), unrounded
    double pitchAngle(const Vector &v)
    {
        return fpatan(-d(v.y), std::sqrt(d(v.z) * d(v.z) + d(v.x) * d(v.x)));
    }

    // the transform of a normal-like vector (A, B, C) by the transpose of the rotation (the sequence of products in); a, b, c are the
    // unrounded register values
    void rotateTranspose(const Transform &t, double a, double b, double c, float &x, float &y, float &z)
    {
        const float (&m)[3][4] = t.matrix;
        x = f((c * d(m[2][0]) + b * d(m[1][0])) + a * d(m[0][0]));
        y = f((a * d(m[0][1]) + c * d(m[2][1])) + b * d(m[1][1]));
        z = f((a * d(m[0][2]) + c * d(m[2][2])) + b * d(m[1][2]));
    }

    const Vector &up() { return Vector::unitY; }
}

bool VehicleHoverProbes::sampleBoxExtent(const BoxExtent &extent, const Transform &o2w, float *out, const Vector &lookAhead)
{
    const float minX = extent.getMin().x, minY = extent.getMin().y, minZ = extent.getMin().z;
    const float maxX = extent.getMax().x, maxZ = extent.getMax().z;
    if (maxX == minX)                       // fcomp [edx + 0x1c]; test ah, 0x44; jnp -> only an exact tie fails
        return false;
    if (maxZ == minZ)
        return false;

    out[0] = f((d(maxX) + d(minX)) * 0.5);                // the centre
    out[2] = f((d(maxZ) + d(minZ)) * 0.5);
    out[3] = maxX;  out[5] = maxZ;                        // +x +z
    out[6] = minX;  out[8] = maxZ;                        // -x +z
    out[9] = minX;  out[11] = minZ;                       // -x -z
    out[12] = maxX; out[14] = minZ;                       // +x -z
    const float (&m)[3][4] = o2w.matrix;
    for (int k = 0; k < 5; ++k)
    {
        float *const p = out + 3 * k;
        p[1] = minY;
        const double x = d(p[0]), y = d(minY), z = d(p[2]);
        const float nx = f(((z * d(m[0][2]) + x * d(m[0][0])) + y * d(m[0][1])) + d(m[0][3]));
        const float ny = f(((x * d(m[1][0]) + y * d(m[1][1])) + z * d(m[1][2])) + d(m[1][3]));
        const float nz = f(((z * d(m[2][2]) + d(m[2][0]) * x) + y * d(m[2][1])) + d(m[2][3]));
        p[0] = nx;
        p[1] = ny;
        p[2] = nz;
        float *const q = p + 15;                           // the look-ahead copy of the point
        q[0] = f(d(p[0]) + d(lookAhead.x));
        q[1] = f(d(p[1]) + d(lookAhead.y));
        q[2] = f(d(p[2]) + d(lookAhead.z));
    }
    return true;
}

bool VehicleHoverProbes::findMinimumHoverPlane(Object *vehicle, float &outRoll, float &outPitch, const Vector &lookAhead)
{
    const float halfPi = VehicleHoverDynamics::getPiOver2();    // pi * 0.5f

    // the parent stands on a solid floor: the plane is the floor's ground normal in the vehicle frame
    if (vehicle->isChildObject())
    {
        if (Object *const parent = vehicle->getAttachedTo())
        {
            if (CollisionProperty *const collision = parent->getCollisionProperty())
            {
                if (Footprint *const footprint = collision->getFootprint())
                {
                    if (footprint->isOnSolidFloor())
                    {
                        const Vector n = footprint->getGroundNormal_w();
                        const float (&m)[3][4] = vehicle->getTransform_o2w().matrix;
                        const float lx = f((d(n.y) * d(m[1][0]) + d(n.z) * d(m[2][0])) + d(n.x) * d(m[0][0]));
                        const float ly = f((d(n.x) * d(m[0][1]) + d(n.y) * d(m[1][1])) + d(n.z) * d(m[2][1]));
                        const float lz = f((d(n.x) * d(m[0][2]) + d(n.y) * d(m[1][2])) + d(n.z) * d(m[2][2]));
                        Vector rollVector(lx, ly, 0.0f);
                        if (rollVector.normalize())
                            outRoll = f(fpatan(-d(rollVector.y), std::sqrt(d(rollVector.x) * d(rollVector.x) + d(rollVector.z) * d(rollVector.z))) + d(halfPi));
                        else
                            outRoll = 0.0f;
                        if (rollVector.x > 0.0f)
                            outRoll = -outRoll;
                        Vector pitchVector(0.0f, ly, lz);
                        if (pitchVector.normalize())
                            outPitch = f(pitchAngle(pitchVector) + d(halfPi));
                        else
                            outPitch = 0.0f;
                        if (pitchVector.z < 0.0f)
                            outPitch = -outPitch;
                        return true;
                    }
                }
            }
        }
    }

    // the terrain below the vehicle
    const Appearance *const appearance = vehicle->getAppearance();
    if (!appearance)
        return false;
    const BoxExtent *const extent = dynamic_cast<const BoxExtent *>(appearance->getExtent());
    if (!extent)
        return false;
    const Transform &o2w = vehicle->getTransform_o2w();
    float points[30] = { 0 };
    if (!sampleBoxExtent(*extent, o2w, points, lookAhead))
        return false;
    TerrainObject *const terrain = TerrainObject::getInstance();
    if (!terrain)
        return false;

    float normals[30] = { 0 };
    const float radius = extent->getSphere().getRadius();                              // *(extent + 0x14)
    const Vector position(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);
    const Vector reference(points[0], points[1], points[2]);
    float normalSumX = 0.0f, normalSumY = 0.0f, normalSumZ = 0.0f;
    float lookSumX = 0.0f, lookSumY = 0.0f, lookSumZ = 0.0f;
    int lookCount = 0;
    float sumDelta = 0.0f;
    float minDelta = 10000.0f;                                                         // 0x461c4000
    for (int i = 0; i < 10; ++i)
    {
        float *const p = points + 3 * i;
        Vector normal(0.0f, 0.0f, 0.0f);
        float height = 0.0f;
        if (!terrain->getHeight(Vector(p[0], p[1], p[2]), height, normal))
            return false;
        float water = 0.0f;
        terrain->getWaterHeight(Vector(p[0], p[1], p[2]), water);                      // the result is not tested
        if (water > height)
        {
            normal = up();
            height = water;
        }
        normals[3 * i] = normal.x;
        normals[3 * i + 1] = normal.y;
        normals[3 * i + 2] = normal.z;
        if (i < 5)
        {
            const double deltaRegister = d(p[1]) - d(height);                       // fsub: st(0) stays unrounded after fst [ebp - 0x38]
            const float delta = f(deltaRegister);
            sumDelta = f(d(sumDelta) + deltaRegister);                               // fadd st(1) adds the unrounded register
            const float lowest = (deltaRegister < d(minDelta)) ? delta : minDelta;   // fcomp [ebp - 0x44] compares the register
            minDelta = (0.0f < lowest) ? lowest : 0.0f;
            p[1] = height;
            normalSumX = f(d(normalSumX) + d(normal.x));
            normalSumY = f(d(normalSumY) + d(normal.y));
            normalSumZ = f(d(normalSumZ) + d(normal.z));
        }
        else
        {
            const float radiusSquared = f(d(radius) * d(radius));
            // the squared distance between the position of the vehicle and the sample, unrounded
            const double dx = d(position.x) - d(p[0]), dy = d(position.y) - d(p[1]), dz = d(position.z) - d(p[2]);
            const double distanceSquared = (dz * dz + dy * dy) + dx * dx;
            if (!(distanceSquared < d(radiusSquared) || distanceSquared == d(radiusSquared)))
            {
                p[1] = height;
                ++lookCount;
                const double ddx = d(p[0]) - d(reference.x);
                const double ddy = d(p[1]) - d(reference.y);
                const float ddz = f(d(p[2]) - d(reference.z));
                lookSumX = f(ddx + d(lookSumX));
                lookSumY = f(d(lookSumY) + ddy);
                lookSumZ = f(d(lookSumZ) + d(ddz));
            }
            p[1] = height;
        }
    }

    // the average normal in the vehicle frame
    const double A = d(normalSumX) * d(0.2f), B = d(normalSumY) * d(0.2f), C = d(normalSumZ) * d(0.2f);
    float averageDelta = f(d(sumDelta) * d(0.2f));
    float lx, ly, lz;
    rotateTranspose(o2w, A, B, C, lx, ly, lz);
    Vector rollVector(lx, ly, 0.0f);
    if (rollVector.normalize())
        outRoll = f(fpatan(-d(rollVector.y), std::sqrt(d(rollVector.x) * d(rollVector.x) + d(rollVector.z) * d(rollVector.z))) + d(halfPi));
    else
        outRoll = 0.0f;
    if (rollVector.x > 0.0f)
        outRoll = -outRoll;
    Vector pitchVector(0.0f, ly, lz);
    if (pitchVector.normalize())
        outPitch = f(pitchAngle(pitchVector) + d(halfPi));
    else
        outPitch = 0.0f;
    if (pitchVector.z < 0.0f)
        outPitch = -outPitch;

    // the farther above the ground, the flatter
    averageDelta = f(d(averageDelta) - d(radius));
    if (averageDelta > 0.0f && radius > 0.0f)
    {
        const double scale = 1.0 / (d(averageDelta) / (d(radius) * 0.5) + 1.0);
        outRoll = f(scale * d(outRoll));
        outPitch = f(scale * d(outPitch));
    }

    // the look-ahead slope can only lower the pitch
    if (lookCount != 0)
    {
        const double inverse = 1.0 / d(static_cast<float>(lookCount));
        const double X = d(lookSumX) * inverse, Y = d(lookSumY) * inverse, Z = d(lookSumZ) * inverse;
        float vx, vy, vz;
        rotateTranspose(o2w, X, Y, Z, vx, vy, vz);
        Vector slope(vx, vy, vz);
        const double angle = slope.normalize() ? pitchAngle(slope) : 0.0;
        if (angle < d(outPitch))
            outPitch = f(angle);
    }
    return true;
}

bool VehicleHoverProbes::findMinimumHoverHeight(Object *vehicle, float &outTargetY, const Vector &lookAhead)
{
    Object *const parent = vehicle->isChildObject() ? vehicle->getAttachedTo() : 0;
    const Transform &o2w = vehicle->getTransform_o2w();
    const float y = o2w.matrix[1][3];
    float minBase = 10000.0f;
    if (parent)
        if (CollisionProperty *const collision = parent->getCollisionProperty())
            if (Footprint *const footprint = collision->getFootprint())
            {
                float groundHeight = 0.0f;
                if (footprint->isOnSolidFloor() && footprint->getGroundHeight(groundHeight))
                    minBase = f(d(y) - d(groundHeight));                                 // fld [esi + 0x50]; fsubr y
            }

    const Appearance *const appearance = vehicle->getAppearance();
    if (!appearance)
        return false;
    const BoxExtent *const extent = dynamic_cast<const BoxExtent *>(appearance->getExtent());
    if (!extent)
        return false;
    float points[30] = { 0 };
    if (!sampleBoxExtent(*extent, o2w, points, lookAhead))
        return false;
    TerrainObject *const terrain = TerrainObject::getInstance();
    if (!terrain)
        return false;

    float minLook = 10000.0f;
    bool foundLook = false, foundBase = false;
    for (int i = 0; i < 10; ++i)
    {
        const float *const p = points + 3 * i;
        float height = 0.0f;
        if (!terrain->getHeight(Vector(p[0], p[1], p[2]), height))
            continue;
        float distance = f(d(p[1]) - d(height));
        if (i >= 5)
        {
            foundLook = true;
            minLook = (distance < minLook) ? distance : minLook;
        }
        else
        {
            foundBase = true;
            float water = 0.0f;
            if (terrain->getWaterHeight(Vector(p[0], p[1], p[2]), water))
            {
                const float surface = (height < water) ? water : height;
                distance = f(d(p[1]) - d(surface));
            }
            minBase = (distance < minBase) ? distance : minBase;
        }
    }
    if (!foundBase)
        return false;
    const float value = f(d(y) - d(minBase));
    outTargetY = value;
    if (foundLook)
    {
        const double lookValue = d(y) - d(minLook);                                    // unrounded (fsub, then fcom against the float)
        if (lookValue > d(value))
            outTargetY = f((d(value) + lookValue) * 0.5);
    }
    return true;
}
