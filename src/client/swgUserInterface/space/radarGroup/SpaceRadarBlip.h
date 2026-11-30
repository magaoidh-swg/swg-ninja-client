// SpaceRadarBlip.h -- the two blip functions the spherical space radars (SwgCuiSpaceRadarSpherical and Spherical2) share.  The original keeps two byte identical copies, one in each
// BlipPane (only the call from renderBlip to convertToWidgetSpace differs); here one implementation serves both panes:
//   convertToWidgetSpace
//   renderBlip
// plus the two CRT calls they depend on and the constants of their translation unit.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SPACERADARBLIP_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SPACERADARBLIP_H

#include "UITypes.h"
#include "Vector.h"
#include "X87Precision.h"

class Object;
class Transform;
class UICanvas;
class UIImage;
class UIWidget;

namespace SpaceRadarBlip
{
    // the statics of the translation unit (static initialisers)
    extern const float BlipSizeLarge;      // 7.0f   Range s_blipSizes(7, 3): the size of a blip at the center
    extern const float BlipSizeSmall;      // 3.0f   and at the edge of the range
    extern const float OneOverPi;          // 1.0f / PI = 0x3ea2f983
    extern const float RadarRadiusScale;   // 0.45f: the blips stay inside 45% of the page size
    extern const float OuterRingSize;      // 15.0f: subtracted from the cone radius

    // _hypot (__cdecl).  The CRT entry sets the control word 0x133f (round to nearest, EXTENDED precision, whatever the program uses) and
    // restores it before it returns, so the result does not depend on the precision of the caller.  Both operands are made positive and divided by the larger one (the quotients stored as
    // doubles), the squares are added (stored as a double), the square root is taken in extended precision and stored as a
    // double, the mantissas of the root and of the larger operand (frexp) are multiplied in extended precision, stored as a double and scaled back by the exponents.
    // The result is a DOUBLE (53 bit): the caller (convertToWidgetSpace) keeps it in the register, so it is not rounded to a single precision value.  The finite, non overflowing path only.
    double crtHypot(const X87::Rounder &r, double x, double y);
    // _CIacos: the CRT entry keeps the precision of the program (it replaces the control word only when it is not 0x27f: (cw & 0x300) | 0x7f), so X87::acos (the model of the
    // environment code) is exact; an argument outside -1 .. 1 (or a NaN) is a domain error whose handler leaves the x87 "real indefinite" (the NEGATIVE quiet NaN, 0xFFF8000000000000)
    double crtAcos(const X87::Rounder &r, double value);

    // convertToWidgetSpace: `widgetPosition` holds the world position of the object on entry and the pixel offset from the pane's center on success (z untouched).
    // Out of the radar range (Game::getSpaceRadarRange) with abortOutOfRange, or without a camera for a ship that is not the piloted one: false.
    bool convertToWidgetSpace(const UIWidget &pane, const Object *ship, Vector &widgetPosition, bool abortOutOfRange, float &targetDistance);
    // the arithmetic of it once the environment is known: the pane size, the position of the ship, the transform that takes the world into the view (the ship's own while it is the
    // piloted ship, else the camera's; null for no camera) and the radar range.  The tests compare this with the original's machine code.
    bool convertToWidgetSpaceCore(const UISize &paneSize, const Vector &shipPosition, const Transform *viewTransform, float radarRange, Vector &widgetPosition, bool abortOutOfRange,
                                  float &targetDistance);

    // renderBlip: one blip image at the world position, sized by its distance (7 .. 3 pixels, doubled for waypoints, brackets, blinking damagers and large ships).
    void renderBlip(const UIWidget &pane, bool blinkEnabled, const Object *ship, UICanvas &canvas, const Vector &worldPos, float worldRadius, UIImage &blip, const UIColor &color,
                    bool allowWaypointArrow, bool isWaypoint, bool isBracket, bool isTargetGroup, bool isBlinking, bool isLargeShip);
    // the drawing half of renderBlip (after convertToWidgetSpace succeeded): `objectPosition` is the pixel offset from the center of the pane, `distanceToTarget`
    // the distance of the object, `radarRange` Game::getSpaceRadarRange.  The tests compare it with the machine code, which keeps the original's convertToWidgetSpace out of the way.
    void drawBlip(const UISize &paneSize, bool blinkEnabled, const Vector &objectPosition, float distanceToTarget, float radarRange, UICanvas &canvas, UIImage &blip, const UIColor &color,
                  bool isWaypoint, bool isBracket, bool isBlinking, bool isLargeShip);

    // the three-way sort of Vector::approximateMagnitude inlined into convertToWidgetSpace for a vector (x, y, 0): the radius of the radar cone
    float approximateConeRadius(float radiusX, float radiusY);
}

#endif
