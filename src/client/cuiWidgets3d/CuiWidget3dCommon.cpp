// CuiWidget3dCommon.cpp -- see CuiWidget3dCommon.h.
#include "CuiWidget3dCommon.h"

#include "BuildingObject.h"
#include "ClientObject.h"
#include "InstallationObject.h"
#include "Light.h"
#include "Object.h"
#include "SharedObjectTemplate.h"
#include "UIUtils.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>

namespace CuiWidget3d
{
    const float kTwoPi = 6.2831855f;

    float wrapAngle(float radians)
    {
        const X87::Rounder q;
        if (radians < 0.0f)
        {
            // divided by 2pi and negated, then stored as a double for the CRT floor
            const double turns = std::floor(-q(static_cast<double>(radians) / static_cast<double>(kTwoPi)));
            return static_cast<float>(q(q((turns + 1.0) * static_cast<double>(kTwoPi)) + static_cast<double>(radians)));
        }
        if (kTwoPi < radians)
        {
            const double turns = std::floor(q(static_cast<double>(radians) / static_cast<double>(kTwoPi)));
            return static_cast<float>(q(static_cast<double>(radians) - q(turns * static_cast<double>(kTwoPi))));
        }
        return radians;
    }

    double angleDifferenceX87(float a, float b)
    {
        const X87::Rounder q;
        double d = q(static_cast<double>(a) - static_cast<double>(b));
        if (d < -static_cast<double>(SharedMath::PI))
            return q(d + static_cast<double>(kTwoPi));
        if (static_cast<double>(SharedMath::PI) < d)
            d = q(d - static_cast<double>(kTwoPi));
        return d;
    }

    float angleDifference(float a, float b)
    {
        return static_cast<float>(angleDifferenceX87(a, b));
    }

    namespace
    {
        std::set<std::string> &reports()
        {
            static std::set<std::string> s;
            return s;
        }
    }

    void reportUnimplemented(const char *what)
    {
        if (reports().insert(what).second)
            std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
    }

    bool wasReported(const char *what)
    {
        return reports().count(what) != 0;
    }

    bool parseVector(const UIString &text, float out[3])
    {
        const UINarrowString s = UIUnicode::wideToNarrow(text);
        const std::string::size_type first = s.find(',');
        if (first == std::string::npos)
            return false;
        const std::string::size_type second = s.find(',', first + 1);
        if (second == std::string::npos)
            return false;
        out[0] = static_cast<float>(std::atof(s.substr(0, first).c_str()));
        out[1] = static_cast<float>(std::atof(s.substr(first + 1, second).c_str()));   // the original passes the end index as the length: the second comma ends atof
        out[2] = static_cast<float>(std::atof(s.substr(second + 1).c_str()));
        return true;
    }

    bool parseColorArgb(const UIString &text, VectorArgb &out)
    {
        UIColor color;
        if (!UIUtils::ParseColor(text, color))
            return false;
        const double k = static_cast<double>(0.003921569f);   // 1 / 255 as a float constant
        out.a = static_cast<float>(static_cast<double>(color.a) * k);
        out.r = static_cast<float>(static_cast<double>(color.r) * k);
        out.g = static_cast<float>(static_cast<double>(color.g) * k);
        out.b = static_cast<float>(static_cast<double>(color.b) * k);
        return true;
    }

    float animationScale(const Object *object, float scaleMaxOverride)
    {
        const SharedObjectTemplate *const objectTemplate = dynamic_cast<const SharedObjectTemplate *>(object->getObjectTemplate());
        if (!objectTemplate)
            return 1.0f;
        const X87::Rounder q;
        const double maximum = scaleMaxOverride != 0.0f ? static_cast<double>(scaleMaxOverride) : static_cast<double>(objectTemplate->getScaleMax());
        return static_cast<float>(q(q(maximum - static_cast<double>(object->getScale().y)) + 1.0));
    }

    bool isBuildingOrInstallation(ClientObject *object)
    {
        return dynamic_cast<BuildingObject *>(object) != nullptr || dynamic_cast<InstallationObject *>(object) != nullptr;
    }

    float colorIntensity(float r, float g, float b)
    {
        const X87::Rounder q;
        const double blue = q(static_cast<double>(std::fabs(b)) * static_cast<double>(0.11f));
        const double green = q(static_cast<double>(std::fabs(g)) * static_cast<double>(0.59f));
        const double red = q(static_cast<double>(std::fabs(r)) * static_cast<double>(0.3f));
        return static_cast<float>(q(q(blue + green) + red));
    }

    void setLightDiffuse(Light &light, const VectorArgb &color)
    {
        light.setDiffuseColor(color);
    }

    void setLightSpecular(Light &light, const VectorArgb &color)
    {
        light.setSpecularColor(color);
    }
}
