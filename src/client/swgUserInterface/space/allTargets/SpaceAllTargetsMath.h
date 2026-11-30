// SpaceAllTargetsMath.h -- the arithmetic of the space target screen (SwgCuiAllTargetsSpace) kept free of widgets and world objects, so that it can be tested alone.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_ALLTARGETS_SPACEALLTARGETSMATH_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_ALLTARGETS_SPACEALLTARGETSMATH_H

#include "X87Precision.h"

#include <cmath>
#include <cstdint>
#include <vector>

namespace SpaceAllTargetsMath
{
    // __ftol: the rounding control set to chop, `fistp qword`, the low dword returned in eax.  A value beyond the int range keeps the low 32 bits of
    // its 64 bit truncation; beyond the 64 bit range (and NaN) the qword is the integer indefinite 0x8000000000000000, whose low dword is 0.
    inline int ftol(double v)
    {
        if (!(v >= -9223372036854775808.0 && v < 9223372036854775808.0))
            return 0;
        return static_cast<int>(static_cast<uint32_t>(static_cast<uint64_t>(static_cast<int64_t>(v))));
    }

    // the divisor of the arrow rotations: pi as a float, added to itself (fld; fadd st0, st0; fstp)
    inline float twoPi() { return 3.14159274101257324f + 3.14159274101257324f; }

    // `fld x; fld y; fpatan; fdiv dword; fstp dword`: the angle of (x, y) at full precision, divided by 2pi at the precision control's width, stored
    // as a float
#if defined(_M_IX86)
    __declspec(noinline) inline float turns(float x, float y)
    {
        const float divisor = twoPi();
        float result;
        __asm {
            fld dword ptr [x]
            fld dword ptr [y]
            fpatan
            fdiv dword ptr [divisor]
            fstp dword ptr [result]
        }
        return result;
    }
#else
    inline float turns(float x, float y)
    {
        const X87::Rounder q;
        return static_cast<float>(q(std::atan2(static_cast<double>(x), static_cast<double>(y)) / static_cast<double>(twoPi())));
    }
#endif

    // cdecl: out, a, b, t: out = a + ftol(fild(b - a) * t) per component (the integer differences wrap like the 32 bit sub)
    inline void lerpPoint(const int32_t a[2], const int32_t b[2], float t, int32_t out[2])
    {
        const X87::Rounder q;
        for (int i = 0; i < 2; ++i)
        {
            const int32_t difference = static_cast<int32_t>(static_cast<uint32_t>(b[i]) - static_cast<uint32_t>(a[i]));
            out[i] = static_cast<int32_t>(static_cast<uint32_t>(ftol(q.mul(static_cast<double>(difference), static_cast<double>(t)))) + static_cast<uint32_t>(a[i]));
        }
    }

    // One clip plane of a Volume: normal (a, b, c) and offset d (16 bytes, the layout reads)
    struct ClipPlane
    {
        float a, b, c, d;
    };

    // Volume::contains(const Vector &): outside as soon as one plane has ((c * z + b * y) + x * a) + d > 0 (an unordered value counts as inside)
    inline bool volumeContains(const ClipPlane *planes, int count, const float p[3])
    {
        const X87::Rounder q;
        for (int i = 0; i < count; ++i)
        {
            const ClipPlane &plane = planes[i];
            const double v = q(q.dot3(plane.c, p[2], plane.b, p[1], p[0], plane.a) + static_cast<double>(plane.d));
            if (v > 0.0)
                return false;
        }
        return true;
    }

    // SwgCuiAllTargetsSpace::worldToScreen (vtable slot 13): a camera space point beyond the far plane is pulled in to 0.9 of the far plane (in place: the
    // caller keeps the scaled point), then the camera's frustum volume decides
    inline bool pullInsideFarPlaneAndTest(float p[3], float farPlane, const ClipPlane *planes, int count)
    {
        if (farPlane < p[2])
        {
            const X87::Rounder q;
            const double factor = q(q(static_cast<double>(farPlane) * static_cast<double>(0.9f)) / static_cast<double>(p[2]));     // fld far; fmul 0.9f; fdiv z
            p[0] = static_cast<float>(q(factor * static_cast<double>(p[0])));
            p[1] = static_cast<float>(q(factor * static_cast<double>(p[1])));
            p[2] = static_cast<float>(q(factor * static_cast<double>(p[2])));
        }
        return volumeContains(planes, count, p);
    }

    // The octagonal distance of the three absolute differences: sorted by the
    // compare-and-swap sequence of the original (first x / y, then z against the smaller, then the survivor against the larger), then
    // (smallest * 0.25 + middle * 0.34375) + largest.  The result stays in the register (both callers use it unstored), hence the double.
    inline double octagonalDistance(float ax, float ay, float az)
    {
        float lowest = ax;                           // [ebp-0x38]
        float middle = ay;                           // [ebp-0x14]
        if (middle < lowest)
        {
            const float t = lowest;
            lowest = middle;
            middle = t;
        }
        float highest = az;                          // the register
        if (highest < lowest)
        {
            const float t = highest;
            highest = lowest;
            lowest = t;
        }
        if (highest < middle)
        {
            const float t = highest;
            highest = middle;
            middle = t;
        }
        const X87::Rounder q;
        return q(q(q(static_cast<double>(lowest) * 0.25) + q(static_cast<double>(middle) * 0.34375)) + static_cast<double>(highest));
    }

    // min(deltaTime, 1): `fld 1.0; fcomp dt; test ah, 5; jp` keeps the frame time unless it is larger than 1 (NaN keeps it)
    inline float clampedFactor(float deltaTime) { return 1.0f < deltaTime ? 1.0f : deltaTime; }

    // (target - current) * factor + current, one rounding per operation, stored as a float
    inline float approach(float current, double target, float factor)
    {
        const X87::Rounder q;
        return static_cast<float>(q(q(q(target - static_cast<double>(current)) * static_cast<double>(factor)) + static_cast<double>(current)));
    }

    // The gun convergence step: without a lead position the distance approaches the maximum, with one it approaches the
    // octagonal distance to the lead position, which is out of range (the lead indicator hidden) when it is beyond the maximum or nearer than the minimum; then
    // the distance is clamped to [minimum, maximum] (the minimum first).
    struct ConvergenceResult
    {
        float distance;
        bool outOfRange;
    };
    inline ConvergenceResult convergenceStep(float current, bool haveLead, double leadDistance, float minimum, float maximum, float deltaTime)
    {
        ConvergenceResult result;
        const float factor = clampedFactor(deltaTime);
        if (!haveLead)
        {
            result.distance = approach(current, maximum, factor);
            result.outOfRange = true;
        }
        else
        {
            result.distance = approach(current, leadDistance, factor);
            // fcom max; test ah, 0x41; je -> beyond; else fcomp min; test ah, 5; jnp -> nearer
            result.outOfRange = leadDistance > maximum || leadDistance < minimum;
        }
        if (result.distance < minimum)
            result.distance = minimum;
        else if (result.distance > maximum)
            result.distance = maximum;
        return result;
    }

    // The muzzle point plus the forward vector times the convergence distance: x adds the register product, y and z store theirs first
    inline void reticlePoint(const float muzzle[3], const float forward[3], float distance, float out[3])
    {
        const X87::Rounder q;
        out[0] = static_cast<float>(q(static_cast<double>(muzzle[0]) + q(static_cast<double>(forward[0]) * static_cast<double>(distance))));
        for (int i = 1; i < 3; ++i)
            out[i] = static_cast<float>(q(static_cast<double>(muzzle[i]) + static_cast<double>(static_cast<float>(q(static_cast<double>(forward[i]) * static_cast<double>(distance))))));
    }

    // ftol(v + 0.5f) (fadd dword; call __ftol)
    inline int roundToInt(float v)
    {
        const X87::Rounder q;
        return ftol(q(static_cast<double>(v) + 0.5));
    }

    // One image of the virtual joystick trail as reads it: location (+0x2c / +0x30) and size (+0x34 / +0x38)
    struct JoystickImage
    {
        bool present;
        int32_t x, y, width, height;
    };

    // the first image stands on the cursor; while the trail is not snapping every later image moves from its centre a fifth of the way towards the
    // screen centre (0.2 * 7 * dt), then from there 7 * dt of the way towards the image before it; snapping puts every image on the cursor.  `locations` gets the
    // top left corner of every present image (SetLocation(point, false)); the snapping flag is cleared afterwards.
    inline void placeVirtualJoystick(const std::vector<JoystickImage> &images, const int32_t cursor[2], const int32_t center[2], float deltaTime, bool snap,
                                     std::vector<int32_t> &locations)
    {
        const X87::Rounder q;
        locations.assign(images.size() * 2, 0);
        int32_t previous[2] = { cursor[0], cursor[1] };
        for (size_t i = 0; i < images.size(); ++i)
        {
            const JoystickImage &image = images[i];
            if (!image.present)
                continue;
            const int32_t halfWidth = image.width / 2;         // cdq; sub eax, edx; sar eax, 1
            const int32_t halfHeight = image.height / 2;
            if (!snap && i != 0)
            {
                const float k = static_cast<float>(q(7.0 * static_cast<double>(deltaTime)));                              // fld 7.0f; fmul dt; fstp [ebp-4]
                const float t = static_cast<float>(q(static_cast<double>(0.2f) * static_cast<double>(k)));                // fld 0.2f; fmul [ebp-4]; fstp [esp]
                const int32_t imageCenter[2] = { image.x + halfWidth, image.y + halfHeight };
                int32_t towardsCenter[2];
                lerpPoint(imageCenter, center, t, towardsCenter);
                int32_t point[2];
                lerpPoint(towardsCenter, previous, k, point);
                locations[i * 2] = point[0] - halfWidth;
                locations[i * 2 + 1] = point[1] - halfHeight;
                previous[0] = point[0];
                previous[1] = point[1];
            }
            else
            {
                locations[i * 2] = previous[0] - halfWidth;
                locations[i * 2 + 1] = previous[1] - halfHeight;
            }
        }
    }

    // The virtual joystick opacity: a cursor that moved more than 5 pixels since the last remembered position shows the trail fully (1.0
    // the position remembered); a still cursor fades it by 0.875 per second, clamped to [0, 1]
    inline float joystickAlpha(float alpha, double cursorMovement, float deltaTime, bool &rememberCursor)
    {
        rememberCursor = false;
        if (cursorMovement > 5.0)
        {
            rememberCursor = true;
            return 1.0f;
        }
        const X87::Rounder q;
        const float faded = static_cast<float>(q(static_cast<double>(alpha) - q(static_cast<double>(0.875f) * static_cast<double>(deltaTime))));
        if (faded < 0.0f)
            return 0.0f;
        if (faded > 1.0f)
            return 1.0f;
        return faded;
    }
}

#endif
