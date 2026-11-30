// SpaceRadarBlip.cpp -- see SpaceRadarBlip.h.
#include "SpaceRadarBlip.h"
#include "SpaceRadarServices.h"

#include "Game.h"
#include "Object.h"
#include "ShipObject.h"
#include "Transform.h"
#include "UICanvas.h"
#include "UIImage.h"
#include "UIWidget.h"
#include "X87Precision.h"

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace SpaceRadarBlip
{
    const float BlipSizeLarge = 7.0f;               // 0x40e00000
    const float BlipSizeSmall = 3.0f;               // 0x40400000
    const float OneOverPi = 0.318309873f;           // 0x3ea2f983: 1.0f / 3.14159274f
    const float RadarRadiusScale = 0.45f;           // 0x3ee66666
    const float OuterRingSize = 15.0f;

    namespace
    {
        const float kSizeFactor = 2.0f;
    }

    // The finite path only (the NaN / infinity / overflow / underflow branches return the CRT's error results and are never reached with pixel sized values).
    // The x87 instructions are the ones of the machine code, run under the control word the CRT sets (extended precision): the intermediate values are stored as doubles at the same places.
    double crtHypot(const X87::Rounder &, double x, double y)
    {
        if (x != x || y != y)
            return x + y;                                                // the NaN handler returns the quiet NaN of the operands (a NaN operand wins)
        if (std::fabs(x) > DBL_MAX || std::fabs(y) > DBL_MAX)
            return HUGE_VAL;                                             // infinity
        double a = x;
        double b = y;
        if (!(a >= 0.0))                                                 // fcomp; sahf; jae
            a = -a;
        if (!(b >= 0.0))
            b = -b;
        const double big = (b <= a) ? a : b;                             // fcomp; sahf; jbe
        if (big == 0.0)
            return 0.0;                                                  // the control word is restored and +0.0 is returned

        unsigned short savedControl = 0;
        const unsigned short extendedControl = 0x037f;                   // round to nearest, 64 bit mantissa, exceptions masked
        double na = 0.0, nb = 0.0, squares = 0.0, root = 0.0, product = 0.0;
        __asm
        {
            fnstcw savedControl
            fldcw extendedControl
            fld qword ptr [a]
            fdiv qword ptr [big]
            fstp qword ptr [na]
            fld qword ptr [b]
            fdiv qword ptr [big]
            fstp qword ptr [nb]
            fld qword ptr [na]
            fmul qword ptr [na]
            fld qword ptr [nb]
            fmul qword ptr [nb]
            faddp st(1), st
            fstp qword ptr [squares]
            fld qword ptr [squares]
            fsqrt
            fstp qword ptr [root]
        }
        int rootExponent = 0, bigExponent = 0;
        const double rootMantissa = std::frexp(root, &rootExponent);
        const double bigMantissa = std::frexp(big, &bigExponent);
        __asm
        {
            fld qword ptr [rootMantissa]
            fmul qword ptr [bigMantissa]
            fstp qword ptr [product]
            fldcw savedControl
        }
        return std::ldexp(product, rootExponent + bigExponent);
    }

    double crtAcos(const X87::Rounder &r, double value)
    {
        if (!(value >= -1.0 && value <= 1.0))
        {
            const uint64_t bits = 0xFFF8000000000000ull;                 // the xword: mantissa 0xC000000000000000, sign 1, exponent 0x7fff
            double indefinite;
            std::memcpy(&indefinite, &bits, sizeof(indefinite));
            return indefinite;
        }
        return X87::acos(r, value);
    }

    // the three-way sort of the inlined Vector::approximateMagnitude (x, y, 0): the smallest weighs 1/4, the middle 11/32, the largest 1
    float approximateConeRadius(float radiusX, float radiusY)
    {
        const X87::Rounder r;
        float a = radiusX < 0.0f ? -radiusX : radiusX;          // fabs, [ebp+0x14]
        float b = radiusY < 0.0f ? -radiusY : radiusY;          // [ebp+0x10]
        double c = 0.0;                                         // fld qword; fabs: the register
        if (b < a)
        {
            const float t = a;
            a = b;
            b = t;
        }
        if (c < static_cast<double>(a))
        {
            const float t = static_cast<float>(c);
            c = a;
            a = t;
        }
        if (c < static_cast<double>(b))
        {
            const float t = static_cast<float>(c);
            c = b;
            b = t;
        }
        const double sum = r(r(r(static_cast<double>(b) * 0.34375) + r(static_cast<double>(a) * 0.25)) + c);
        return static_cast<float>(r(sum - 15.0));
    }

    bool convertToWidgetSpace(const UIWidget &pane, const Object *ship, Vector &widgetPosition, bool abortOutOfRange, float &targetDistance)
    {
        const Vector shipPosition = ship->getTransform_o2w().getPosition_p();           // the transform's +0xc / +0x1c / +0x2c
        const float radarRange = Game::getSpaceRadarRange();

        // the transform that takes the world position into the view: the piloted ship's own, else the camera's (no camera: nothing to show)
        const Transform *viewTransform = nullptr;
        if (ship == SpaceRadarServices::getPlayerPilotedShip())
            viewTransform = &ship->getTransform_o2w();
        else if (const Object *const camera = Game::getCamera())
            viewTransform = &camera->getTransform_o2w();
        return convertToWidgetSpaceCore(pane.GetSize(), shipPosition, viewTransform, radarRange, widgetPosition, abortOutOfRange, targetDistance);
    }

    bool convertToWidgetSpaceCore(const UISize &paneSize, const Vector &shipPosition, const Transform *viewTransform, float radarRange, Vector &widgetPosition,
                                  bool abortOutOfRange, float &targetDistance)
    {
        const X87::Rounder r;

        // (dz^2 + dy^2) + dx^2, stored as a float
        const double dx = r(static_cast<double>(widgetPosition.x) - shipPosition.x);
        const double dy = r(static_cast<double>(widgetPosition.y) - shipPosition.y);
        const double dz = r(static_cast<double>(widgetPosition.z) - shipPosition.z);
        const float distanceSquared = static_cast<float>(r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx)));

        if (abortOutOfRange)
        {
            const double rangeSquared = r(static_cast<double>(radarRange) * radarRange);
            if (static_cast<double>(distanceSquared) > rangeSquared)                    // fcompp, `test ah, 0x41`: unordered continues
                return false;
        }

        targetDistance = static_cast<float>(std::sqrt(static_cast<double>(distanceSquared)));      // fsqrt

        Vector local(0.0f, 0.0f, 0.0f);
        if (!viewTransform)
            return false;
        viewTransform->rotateTranslate_p2l(&widgetPosition, &local, 1);

        // the angle off the view axis, as a fraction of PI
        float renderScale = 1.0f;
        if (targetDistance > local.z)
        {
            const double ratio = r(static_cast<double>(local.z) / targetDistance);
            renderScale = static_cast<float>(r(crtAcos(r, ratio) * static_cast<double>(OneOverPi)));
        }

        const double zDistance = crtHypot(r, local.x, local.y);                            // stays in the register

        const float radiusX = static_cast<float>(r(static_cast<double>(paneSize.x) * RadarRadiusScale));    // fild [this+0x34]; fmul
        const float radiusY = static_cast<float>(r(static_cast<double>(paneSize.y) * RadarRadiusScale));    // [this+0x38]

        float widgetX = radiusX;
        float widgetY = radiusY;
        if (zDistance > static_cast<double>(FLT_MIN))
        {
            const double zInverse = r(1.0 / zDistance);
            widgetX = static_cast<float>(r(r(r(static_cast<double>(local.x) * zInverse) * radiusX) * renderScale));
            const double widgetYRegister = r(r(r(zInverse * local.y) * radiusY) * renderScale);
            widgetY = static_cast<float>(widgetYRegister);
            // fst [ebp-8] stores the float while the register (not its float rounding) goes to the second hypot call; the x operand is reloaded from memory
            const float outwardFloat = static_cast<float>(crtHypot(r, widgetX, widgetYRegister));      // fstp dword [ebp+8]
            const float coneRadius = approximateConeRadius(radiusX, radiusY);

            if (!(outwardFloat < coneRadius) && outwardFloat > FLT_MIN)
            {
                const double diagonalInverse = r(1.0 / outwardFloat);
                const float clampedX = static_cast<float>(r(r(static_cast<double>(widgetX) * diagonalInverse) * coneRadius));
                const float clampedY = static_cast<float>(r(r(diagonalInverse * widgetY) * coneRadius));
                widgetPosition.x = clampedX;
                widgetPosition.y = -clampedY;
                return true;
            }
        }
        widgetPosition.x = widgetX;
        widgetPosition.y = -widgetY;
        return true;
    }

    void renderBlip(const UIWidget &pane, bool blinkEnabled, const Object *ship, UICanvas &canvas, const Vector &worldPos, float /*worldRadius*/, UIImage &blip, const UIColor &color,
                    bool /*allowWaypointArrow*/, bool isWaypoint, bool isBracket, bool /*isTargetGroup*/, bool isBlinking, bool isLargeShip)
    {
        Vector objectPosition(worldPos);
        float distanceToTarget = Game::getSpaceRadarRange();                            // stored in the argument slot
        if (!convertToWidgetSpace(pane, ship, objectPosition, true, distanceToTarget))
            return;
        drawBlip(pane.GetSize(), blinkEnabled, objectPosition, distanceToTarget, Game::getSpaceRadarRange(), canvas, blip, color, isWaypoint, isBracket, isBlinking, isLargeShip);
    }

    void drawBlip(const UISize &paneSize, bool blinkEnabled, const Vector &objectPosition, float distanceToTarget, float radarRange, UICanvas &canvas, UIImage &blip, const UIColor &color,
                  bool isWaypoint, bool isBracket, bool isBlinking, bool isLargeShip)
    {
        const X87::Rounder r;
        const UIColor oldColor = canvas.GetColor();
        canvas.SetColor(color);
        canvas.ModifyColor(blip.GetBackgroundTint());                                   // the tint at +0x94

        // blipScale = clamp(distance / range, 0, 1); the width = ((3 - 7) * scale + 7) * bracket * waypoint, truncated
        double scale = r(static_cast<double>(distanceToTarget) / radarRange);                // fdivr: the range is read again
        if (scale < 0.0)
            scale = 0.0;
        else if (scale > 1.0)
            scale = 1.0;
        const double bracketFactor = isBracket ? static_cast<double>(kSizeFactor) : 1.0;
        const double waypointFactor = isWaypoint ? static_cast<double>(kSizeFactor) : 1.0;
        double size = r(r(r(static_cast<double>(BlipSizeSmall) - BlipSizeLarge) * scale) + BlipSizeLarge);
        size = r(size * bracketFactor);
        size = r(size * waypointFactor);
        long blipWidthAbs = UIFtol(size);                                               // __ftol

        if (isBlinking)
            blipWidthAbs *= blinkEnabled ? 2 : 1;                                       // [this+0x12c]

        long blipWidth = blipWidthAbs < 3 ? 3 : (blipWidthAbs > 0x13 ? 0x13 : blipWidthAbs);
        if (isLargeShip)
            blipWidth *= 2;

        const long x = (paneSize.x - blipWidth) / 2 + UIFtol(objectPosition.x);
        const long y = (paneSize.y - blipWidth) / 2 + UIFtol(objectPosition.y);

        blip.SetSize(UISize(blipWidth, blipWidth));                                     // vtable +0x78
        canvas.Translate(x, y);
        blip.Render(canvas);                                                            // vtable +0xd0
        canvas.Translate(-x, -y);
        canvas.SetColor(oldColor);
    }
}
