// AllTargetsMath.h -- the pure arithmetic of the target brackets (SwgCuiAllTargets), kept free of widgets and world access so it is testable on its own.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_ALLTARGETSMATH_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_ALLTARGETSMATH_H

#include "CombatHudHost.h"
#include "Transform.h"
#include "UITypes.h"
#include "Vector.h"

#include <cmath>
#include <vector>

namespace AllTargetsMath
{
    // 2 * pi: the divisor of every arrow rotation (global = pi + pi, initialised by the static initialiser)
    inline float twoPi() { return 3.14159274101257324f + 3.14159274101257324f; }

    struct ArgbVector
    {
        float a, r, g, b;
    };

    // the colour of a damage number.  The largest of the three damage amounts picks the base colour (ties go to the first
    // that is not smaller: health, then action, then mind -> solidRed / solidGreen / solidBlue), and the other two amounts add their share of the largest to the
    // matching channel.  Alpha is always 1.  (fild / fidiv / fadd on the x87 at 24 bit precision = single precision float operations.)
    inline ArgbVector damageColorVector(int health, int action, int mind)
    {
        ArgbVector out = { 1.0f, 0.0f, 0.0f, 0.0f };
        int dominant;                                                       // the divisor
        int index;                                                          // which of the three amounts is the largest
        if (!(health < action || health < mind))
        {
            out.r = 1.0f;                                                   // VectorArgb::solidRed
            dominant = health;
            index = 0;
        }
        else if (!(action < health || action < mind))
        {
            out.g = 1.0f;                                                   // VectorArgb::solidGreen
            dominant = action;
            index = 1;
        }
        else
        {
            out.b = 1.0f;                                                   // VectorArgb::solidBlue
            dominant = mind;
            index = 2;
        }
        if (index != 0 && health != 0)
            out.r = static_cast<float>(health) / static_cast<float>(dominant) + out.r;
        if (index != 1 && action != 0)
            out.g = static_cast<float>(action) / static_cast<float>(dominant) + out.g;
        if (index != 2 && mind != 0)
            out.b = static_cast<float>(mind) / static_cast<float>(dominant) + out.b;
        return out;
    }

    // VectorArgb -> four bytes (red, green, blue, alpha), each channel truncated (__ftol) from (value * 255.0f)
    inline UIColor toUiColor(const ArgbVector &v)
    {
        return UIColor(static_cast<unsigned char>(static_cast<int>(v.r * 255.0f)), static_cast<unsigned char>(static_cast<int>(v.g * 255.0f)),
                       static_cast<unsigned char>(static_cast<int>(v.b * 255.0f)), static_cast<unsigned char>(static_cast<int>(v.a * 255.0f)));
    }

    inline UIColor damageColor(int health, int action, int mind) { return toUiColor(damageColorVector(health, action, mind)); }

    // a point is inside when no clip plane has it strictly on its positive side (a*x + b*y + c*z + d > 0 is outside)
    inline bool pointInsideClipPlanes(const std::vector<CombatHud::ClipPlane> &planes, const float point[3])
    {
        for (size_t i = 0; i < planes.size(); ++i)
        {
            const CombatHud::ClipPlane &p = planes[i];
            const float v = point[2] * p.c + point[1] * p.b + point[0] * p.a + p.d;       // the code sums z, y, x, then the offset
            if (v >= 0.0f && !(v == 0.0f))
                return false;
        }
        return true;
    }

    // Transform::rotateTranslate_p2l (shared math) -- subtract the translation, then project on the three axes, the products summed z first:
    // (z * m2k + y * m1k) + x * m0k.  The original open codes the same expression for the waypoint arrows.
    inline void rotateTranslateP2L(const CombatHud::CameraFrame &frame, const float in[3], float out[3])
    {
        Transform transform(Transform::IF_none);
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 4; ++c)
                transform.matrix[r][c] = frame.matrix[r][c];
        const Vector local = transform.rotateTranslate_p2l(Vector(in[0], in[1], in[2]));
        out[0] = local.x;
        out[1] = local.y;
        out[2] = local.z;
    }

    inline void cameraSpace(const CombatHud::CameraFrame &frame, const float world[3], float out[3]) { rotateTranslateP2L(frame, world, out); }

    // Vector::normalize (shared math) with the 1e-05 floor (false and untouched below it); the squared length is summed z, x, y
    inline bool normalize(float v[3])
    {
        Vector vector(v[0], v[1], v[2]);
        if (!vector.normalize())
            return false;
        v[0] = vector.x;
        v[1] = vector.y;
        v[2] = vector.z;
        return true;
    }

    // The arrow rotation (in turns) of for a target centre.  Space: the direction in camera space, normalised, atan2(x, y) / 2pi.  Ground: the angle of the
    // direction to the target in the ground plane minus the camera's forward angle (atan2(forward.x, forward.z), stored as a float), divided by 2pi.  The fpatan
    // result stays in extended precision; the subtraction and the division are 24 bit.
    inline float arrowRotation(bool space, const CombatHud::CameraFrame &frame, const float target[3])
    {
        if (space)
        {
            float local[3];
            rotateTranslateP2L(frame, target, local);
            normalize(local);
            const double angle = std::atan2(static_cast<double>(local[0]), static_cast<double>(local[1]));
            return static_cast<float>(angle / static_cast<double>(twoPi()));
        }
        const float forward = static_cast<float>(std::atan2(static_cast<double>(frame.matrix[0][2]), static_cast<double>(frame.matrix[2][2])));
        const float dz = target[2] - frame.matrix[2][3];
        const float dx = target[0] - frame.matrix[0][3];
        const float difference = static_cast<float>(std::atan2(static_cast<double>(dx), static_cast<double>(dz)) - static_cast<double>(forward));
        return difference / twoPi();
    }

    // The squared distance (summed z, y, x) of two points
    inline float distanceSquared(const float a[3], const float b[3])
    {
        const float dx = a[0] - b[0];
        const float dy = a[1] - b[1];
        const float dz = a[2] - b[2];
        return dz * dz + dy * dy + dx * dx;
    }

    // The size / opacity of one status window (between the call): `distanceSquaredToCamera` is the squared distance from the
    // camera, `range` the targeting range.  fade = 1 - (d - range / 2) / (range - range / 2) beyond half the range (else 1);  x = max(1 - d^2 / range, 0);  the size
    // is (minimum + trunc(x * span)) per axis.
    struct StatusLayout
    {
        float opacity;
        int width;
        int height;
    };

    inline StatusLayout statusLayout(float distanceSquaredToCamera, float range, int minWidth, int minHeight, int spanWidth, int spanHeight)
    {
        StatusLayout out;
        const float half = range * 0.5f;
        const float distance = std::sqrt(distanceSquaredToCamera);
        out.opacity = 1.0f;
        if (half < distance)
            out.opacity = 1.0f - (distance - half) / (range - half);
        float x = 1.0f - distanceSquaredToCamera / range;
        if (!(0.0f < x))
            x = 0.0f;
        out.height = minHeight + static_cast<int>(x * static_cast<float>(spanHeight));
        out.width = minWidth + static_cast<int>(x * static_cast<float>(spanWidth));
        return out;
    }
}

#endif
