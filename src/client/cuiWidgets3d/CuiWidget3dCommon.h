// CuiWidget3dCommon.h -- helpers shared by the 3D object widgets (CuiWidget3dObjectViewer, CuiWidget3dPaperdoll, CuiWidget3dObjectListViewer).
#ifndef SWG_CLIENT_CUIWIDGETS3D_COMMON_H
#define SWG_CLIENT_CUIWIDGETS3D_COMMON_H

#include "Colors.h"
#include "MathCommon.h"
#include "UIString.h"

class ClientObject;
class Light;
class Object;

namespace CuiWidget3d
{
    // The widgets keep angles as floats; 6.2831855f (0x40c90fdb) is the constant.  Pi, the literal 3.1415927f, is SharedMath::PI.
    extern const float kTwoPi;

    // a < 0: (floor(-(a / 2pi)) + 1) * 2pi + a;  a > 2pi: a - floor(a / 2pi) * 2pi;  otherwise a unchanged.  (A value of exactly 2pi stays 2pi.)
    float wrapAngle(float radians);

    // d = a - b, brought into [-pi, pi] by one 2pi correction.
    float angleDifference(float a, float b);
    // the same value as the x87 code leaves it in st(0) (rounded to the precision control only): the camera easing of multiplies it further
    double angleDifferenceX87(float a, float b);

    // "UNIMPLEMENTED: <what>" on stderr, once per distinct text (the reports of this library); wasReported is for the tests
    void reportUnimplemented(const char *what);
    bool wasReported(const char *what);

    // CuiUtils: "x,y,z" -> three floats (CRT atof of each part); false unless the text holds two commas.  The third part runs to the end of the text.
    bool parseVector(const UIString &text, float out[3]);
    // CuiUtils: a UIUtils::ParseColor colour as a float colour {a, r, g, b} (channel / 255)
    bool parseColorArgb(const UIString &text, VectorArgb &out);

    // the factor that compensates the scale of an animated object: (scaleMaxOverride, or the template's scale maximum when it is 0) - the object's scale.y + 1
    // 1 for an object without a SharedObjectTemplate.
    float animationScale(const Object *object, float scaleMaxOverride);
    // the BuildingObject / InstallationObject dynamic_cast pair
    bool isBuildingOrInstallation(ClientObject *object);
    inline float F(double v) { return static_cast<float>(v); }

    // The colour intensity every widget stores next to a colour (|r| * 0.3 + |g| * 0.59 + |b| * 0.11); the order of the three products follows the
    // inlined copies in the constructors and the property setters (blue, green, red) -- the same expression Light.cpp uses for.
    float colorIntensity(float r, float g, float b);

    // The inlined `Light::setDiffuseColor` of the widgets' property setters (0xa65a.. / LightAmbientColor, LightColor): colour A0, its
    // intensity, the scaled colour A1 (scale = the light's +0xb8) and its intensity.
    void setLightDiffuse(Light &light, const VectorArgb &color);
    // The matching specular block (+0xd0 .. +0xf8): colour B0, intensity, B1 = scale (+0xe4) * B0, intensity.
    void setLightSpecular(Light &light, const VectorArgb &color);
}

#endif
