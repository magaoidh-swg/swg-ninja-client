// ParticleEmitterShape.cpp -- see ParticleEmitterShape.h.
#include "ParticleEmitterShape.h"
#include "MathCommon.h"
#include "Random.h"
#include "X87Precision.h"
#include "ClientX87.h"        // the x87 blocks below as ml64 routines
#include "X87Instructions.h"

#include <cstdint>
#include <cstring>

namespace
{
    // pi is SharedMath::PI (the client reads its own copy of the float)
    const double kOneOverRandMax = 4.656612873077393e-10;  // float 2^-31
    const double kTwoOverRandMax = 9.313225746154785e-10;  // float 2^-30

    inline float flipSign(float v)
    {
        uint32_t u;
        std::memcpy(&u, &v, 4);
        u ^= 0x80000000u;
        std::memcpy(&v, &u, 4);
        return v;
    }

    // r % 2 != 0 with the signed remainder of the original (and eax, 0x80000001 ...)
    inline bool odd(int32_t r) { return (r % 2) != 0; }

    // fild r; fmul 2^-30; fsub 1.0 : a value in [-1, 1) rounded once to float
    inline float unitRange(int32_t r)
    {
        const X87::Rounder rnd;   // every x87 operation is rounded to the precision control (24 bits in the retail client): X87Precision.h
        return static_cast<float>(rnd(rnd(static_cast<double>(r) * kTwoOverRandMax) - 1.0));
    }

    // angle = (pi - (-pi)) * r * 2^-31 + (-pi) on the x87 stack (53 bit precision control)
    inline double randomAngle()
    {
        const int32_t r = Random::random();
        const X87::Rounder rnd;   // every x87 operation is rounded to the precision control (24 bits in the retail client): X87Precision.h
        const double negPi = static_cast<double>(-SharedMath::PI);
        const double t = rnd(static_cast<double>(r) * rnd(static_cast<double>(SharedMath::PI) - negPi));
        return rnd(rnd(t * kOneOverRandMax) + negPi);
    }
}

ParticleEmitterShape *ParticleEmitterShape::createEmitterShape(int shape)
{
    switch (shape)
    {
        case Shape_circle:    return new ParticleEmitterShapeCircle;
        case Shape_sphere:    return new ParticleEmitterShapeSphere;
        case Shape_rectangle: return new ParticleEmitterShapeRectangle;
        case Shape_cube:      return new ParticleEmitterShapeCube;
        case Shape_line:      return new ParticleEmitterShapeLine;
        case Shape_x:         return new ParticleEmitterShapeX;
    }
    return nullptr;
}

// ---- Circle -----------------------------------------------------------------------------------------------------------------------------
ParticleEmitterShape *ParticleEmitterShapeCircle::createEmitterShape() const { return new ParticleEmitterShapeCircle; }
ParticleEmitterShape::Shape ParticleEmitterShapeCircle::getEnum() const { return Shape_circle; }

// a point on the unit circle in the XZ plane
Vector ParticleEmitterShapeCircle::getValue() const
{
    Vector result;
    const double angle = randomAngle();
    result.y = 0.0f;
    float x, z;
    // x64: fld angle; fld st(0); fcos; fstp x; fsin; fstp z -- two independent loads of the same value (ClientX87_x64.asm, X87Instructions_x64.asm)
    x = X87::Instr::fcosToFloat(angle);
    z = X87::Instr::fsinToFloat(angle);
    result.x = x;
    result.z = z;
    return result;
}

// ---- Sphere -----------------------------------------------------------------------------------------------------------------------------
ParticleEmitterShape *ParticleEmitterShapeSphere::createEmitterShape() const { return new ParticleEmitterShapeSphere; }
ParticleEmitterShape::Shape ParticleEmitterShapeSphere::getEnum() const { return Shape_sphere; }

// the first angle is stored to a float, the second stays an x87 register value
Vector ParticleEmitterShapeSphere::getValue() const
{
    const float lon = static_cast<float>(randomAngle());
    const double lat = randomAngle();
    float x, y, z;
    {
        float out[3];
        ClientX87::particleSphere(lat, lon, out);   // x64: the block below as an ml64 routine
        x = out[0];
        y = out[1];
        z = out[2];
    }
    return Vector(x, y, z);
}

// ---- Rectangle --------------------------------------------------------------------------------------------------------------------------
ParticleEmitterShape *ParticleEmitterShapeRectangle::createEmitterShape() const { return new ParticleEmitterShapeRectangle; }
ParticleEmitterShape::Shape ParticleEmitterShapeRectangle::getEnum() const { return Shape_rectangle; }

// a point on the border of the square [-1,1] x [-1,1] in the XZ plane (one coordinate +-1, the other uniform)
Vector ParticleEmitterShapeRectangle::getValue() const
{
    const int32_t side = Random::random() % 2;
    float x, z;
    if (side == 0)
    {
        x = odd(Random::random()) ? 1.0f : -1.0f;
        z = unitRange(Random::random());
    }
    else
    {
        x = unitRange(Random::random());
        z = odd(Random::random()) ? 1.0f : -1.0f;
    }
    return Vector(x, 0.0f, z);
}

// ---- Cube -------------------------------------------------------------------------------------------------------------------------------
ParticleEmitterShape *ParticleEmitterShapeCube::createEmitterShape() const { return new ParticleEmitterShapeCube; }
ParticleEmitterShape::Shape ParticleEmitterShapeCube::getEnum() const { return Shape_cube; }

// a point on the surface of the cube: one axis (picked with random % 3) is +-1, the other two are uniform
Vector ParticleEmitterShapeCube::getValue() const
{
    const int32_t axis = Random::random() % 3;
    const int32_t second = Random::random();
    float x, y, z;
    if (axis == 0)
    {
        x = odd(second) ? 1.0f : -1.0f;
        y = unitRange(Random::random());
        z = unitRange(Random::random());
    }
    else
    {
        x = unitRange(second);
        if (axis == 1)
        {
            y = odd(Random::random()) ? 1.0f : -1.0f;
            z = unitRange(Random::random());
        }
        else
        {
            y = unitRange(Random::random());
            z = odd(Random::random()) ? 1.0f : -1.0f;
        }
    }
    return Vector(x, y, z);
}

// ---- Line -------------------------------------------------------------------------------------------------------------------------------
ParticleEmitterShape *ParticleEmitterShapeLine::createEmitterShape() const { return new ParticleEmitterShapeLine; }
ParticleEmitterShape::Shape ParticleEmitterShapeLine::getEnum() const { return Shape_line; }

// one of the two end points (0, 0, +-1) of a line along Z
Vector ParticleEmitterShapeLine::getValue() const
{
    const float z = odd(Random::random()) ? -1.0f : 1.0f;
    return Vector(0.0f, 0.0f, z);
}

// ---- X ----------------------------------------------------------------------------------------------------------------------------------
ParticleEmitterShape *ParticleEmitterShapeX::createEmitterShape() const { return new ParticleEmitterShapeX; }
ParticleEmitterShape::Shape ParticleEmitterShapeX::getEnum() const { return Shape_x; }

// one of the four points (+-1, 0, 0) / (0, 0, +-1)
Vector ParticleEmitterShapeX::getValue() const
{
    float x = 0.0f;
    float z = 0.0f;
    if (odd(Random::random()))
        x = 1.0f;
    else
        z = 1.0f;
    if (odd(Random::random()))
    {
        x = flipSign(x);
        z = flipSign(z);
    }
    return Vector(x, 0.0f, z);
}
