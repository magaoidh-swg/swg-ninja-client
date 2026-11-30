// EnvironmentMath.h -- the CRT arc cosine the environment code calls, evaluated the way the retail client evaluates it.
//
#ifndef SWG_CLIENT_ENVIRONMENT_ENVIRONMENTMATH_H
#define SWG_CLIENT_ENVIRONMENT_ENVIRONMENTMATH_H

#include <cmath>
#include <limits>

namespace EnvironmentMath
{
    inline double retailAcos(float x)
    {
        if (!(std::fabs(x) < 1.0f))
        {
            if (x == 1.0f)
                return 0.0;
            if (x == -1.0f)
                return 3.14159265358979323846;
            return std::numeric_limits<double>::quiet_NaN();
        }
        const float onePlus = 1.0f + x;
        const float oneMinus = 1.0f - x;
        const float product = onePlus * oneMinus;
        const float root = std::sqrt(product);
        return std::atan2(static_cast<double>(root), static_cast<double>(x));
    }
}

#endif
