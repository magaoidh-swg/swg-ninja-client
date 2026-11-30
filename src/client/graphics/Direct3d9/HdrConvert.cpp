// HdrConvert.cpp -- see HdrConvert.h.  Written from IEC 61966-2-1 (the sRGB curve), IEC 61966-2-2 (scRGB, 1.0 = 80 nits) and Reinhard et al. 2002
// (the extended operator, equation 4).  No code from any other project.
#include "HdrConvert.h"

#include <algorithm>
#include <cmath>

namespace Direct3d9Hdr
{
    double srgbToLinear(double v)
    {
        if (!(v > 0.0))
            return 0.0;
        return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    }

    double linearToSrgb(double l)
    {
        if (!(l > 0.0))
            return 0.0;
        return l <= 0.0031308 ? l * 12.92 : 1.055 * std::pow(l, 1.0 / 2.4) - 0.055;
    }

    RollOff rollOffFor(double paperWhite, double peak, bool highlights)
    {
        RollOff r;
        if (!highlights || paperWhite <= 0.0)
            return r;
        r.on = true;
        const double h = peak / paperWhite - 1.0;
        if (h > 1e-6)
        {
            r.headroom = h;
            r.white = (srgbToLinear(kContentMaxEncoded) - 1.0) / h;
        }
        return r;
    }

    double rollOff(double m, const RollOff &r)
    {
        if (!(m > 1.0))
            return m;
        if (r.headroom <= 0.0 || r.white <= 0.0)
            return 1.0;
        const double e = (std::min)((m - 1.0) / r.headroom, r.white);
        return 1.0 + r.headroom * e * (1.0 + e / (r.white * r.white)) / (1.0 + e);
    }

    void convertPixel(const double in[3], const ConvertParameters &p, double out[3])
    {
        double l[3];
        for (int c = 0; c < 3; ++c)
        {
            double v = in[c] > 0.0 ? in[c] : 0.0;
            if (!p.highlights && v > 1.0)
                v = 1.0;
            l[c] = srgbToLinear(v);
        }
        if (p.highlights)
        {
            const double m = (std::max)(l[0], (std::max)(l[1], l[2]));
            if (m > 1.0)
            {
                const double k = rollOff(m, rollOffFor(p.paperWhite, p.peak, true)) / m;
                for (double &c : l)
                    c *= k;
            }
        }
        const double scale = p.paperWhite / kScRgbWhiteNits;
        for (int c = 0; c < 3; ++c)
            out[c] = l[c] * scale;
    }

    void shaderConstants(const ConvertParameters &p, unsigned width, unsigned height, float c34[4], float c35[4])
    {
        const RollOff r = rollOffFor(p.paperWhite, p.peak, p.highlights);
        c34[0] = static_cast<float>(p.paperWhite / kScRgbWhiteNits);
        c34[1] = static_cast<float>(r.headroom);
        c34[2] = r.headroom > 0.0 ? static_cast<float>(1.0 / r.headroom) : 0.0f;
        c34[3] = static_cast<float>(r.white);
        c35[0] = r.white > 0.0 ? static_cast<float>(1.0 / (r.white * r.white)) : 0.0f;
        c35[1] = width ? 1.0f / static_cast<float>(width) : 0.0f;
        c35[2] = height ? 1.0f / static_cast<float>(height) : 0.0f;
        c35[3] = 0.0f;
    }

    double maxContentLight(const ConvertParameters &p)
    {
        const RollOff r = rollOffFor(p.paperWhite, p.peak, p.highlights);
        return r.on && r.headroom > 0.0 ? p.peak : p.paperWhite;
    }
}
