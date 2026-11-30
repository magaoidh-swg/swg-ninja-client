// no original counterpart: see Direct3d9SmaaTables.h.
// Direct3d9SmaaTables.cpp
//
// Written from the published description of SMAA (Jimenez, Echevarria, Sousa, Gutierrez, Eurographics 2012) and of the
// morphological antialiasing it extends (Reshetov, HPG 2009; Jimenez et al., GPU Pro 2): the area texture of the revectorised silhouette and the search
// texture that decodes a bilinear fetch of the edge texture.  No code or data from any
// other project.
#include "Direct3d9SmaaTables.h"

#include <algorithm>
#include <cmath>

namespace Direct3d9
{
namespace smaa
{
namespace
{
    // the height of the silhouette at an end with this crossing code: -1/2 (the crossing edge below / right), +1/2 (above / left), 0 (none, or both: no
    // slope from there)
    double endHeight(uint32_t code) { return code == 1 ? -0.5 : code == 2 ? 0.5 : 0.0; }

    // the integral of max(g(t), 0) over [t0, t1] for the linear function with g(t0) = g0, g(t1) = g1
    double positivePart(double t0, double t1, double g0, double g1)
    {
        if (t1 <= t0)
            return 0.0;
        if (g0 >= 0.0 && g1 >= 0.0)
            return 0.5 * (g0 + g1) * (t1 - t0);
        if (g0 <= 0.0 && g1 <= 0.0)
            return 0.0;
        const double root = t0 + (t1 - t0) * g0 / (g0 - g1);
        return g0 > 0.0 ? 0.5 * g0 * (root - t0) : 0.5 * g1 * (t1 - root);
    }

    // the bits of a search code: (e(k, above), e(k + 1, above), e(k, below), e(k + 1, below)) with weights 1, 3, 7, 21; false when no subset sums to the code
    bool decode(uint32_t code, bool &a0, bool &a1, bool &b0, bool &b1)
    {
        for (uint32_t m = 0; m < 16; ++m)
        {
            const uint32_t sum = ((m & 1) ? 1u : 0u) + ((m & 2) ? 3u : 0u) + ((m & 4) ? 7u : 0u) + ((m & 8) ? 21u : 0u);
            if (sum != code)
                continue;
            a0 = (m & 1) != 0;
            a1 = (m & 2) != 0;
            b0 = (m & 4) != 0;
            b1 = (m & 8) != 0;
            return true;
        }
        return false;
    }

    uint32_t crossingOf(bool below, bool above) { return (below ? 1u : 0u) | (above ? 2u : 0u); }
}

void area(uint32_t nearCode, uint32_t farCode, uint32_t d1, uint32_t d2, double &above, double &below)
{
    // the silhouette over the line [0, d] (d = d1 + d2 + 1 pixels): (0, h1) -> (d / 2, 0) -> (d, h2), linear in each half; this pixel is [d1, d1 + 1]
    const double d = static_cast<double>(d1) + static_cast<double>(d2) + 1.0, m = 0.5 * d;
    const double h1 = endHeight(nearCode), h2 = endHeight(farCode);
    const double t0 = static_cast<double>(d1), t1 = t0 + 1.0;
    above = below = 0.0;
    // the near half [0, m] and the far half [m, d], each linear
    const double segments[2][2] = { { std::max(t0, 0.0), std::min(t1, m) }, { std::max(t0, m), std::min(t1, d) } };
    for (int s = 0; s < 2; ++s)
    {
        const double a = segments[s][0], b = segments[s][1];
        if (b <= a)
            continue;
        // the value at the segment's ends, from its own linear piece (at t = m both pieces are 0)
        const double ga = s == 0 ? h1 * (1.0 - a / m) : h2 * (a - m) / m;
        const double gb = s == 0 ? h1 * (1.0 - b / m) : h2 * (b - m) / m;
        above += positivePart(a, b, ga, gb);
        below += positivePart(a, b, -ga, -gb);
    }
}

std::vector<uint32_t> areaTexture()
{
    std::vector<uint32_t> t(static_cast<size_t>(kAreaWidth) * kAreaHeight, 0xFF000000u);
    for (uint32_t c1 = 0; c1 < 4; ++c1)
        for (uint32_t c2 = 0; c2 < 4; ++c2)
            for (uint32_t d2 = 0; d2 < kAreaSide; ++d2)
                for (uint32_t d1 = 0; d1 < kAreaSide; ++d1)
                {
                    double up = 0, down = 0;
                    area(c1, c2, d1, d2, up, down);
                    const uint32_t r = static_cast<uint32_t>(std::lround(std::min(1.0, up) * 255.0));
                    const uint32_t g = static_cast<uint32_t>(std::lround(std::min(1.0, down) * 255.0));
                    t[static_cast<size_t>(c2 * kAreaSide + d2) * kAreaWidth + c1 * kAreaSide + d1] = 0xFF000000u | (r << 16) | (g << 8);
                }
    return t;
}

void searchStep(bool towardsNear, uint32_t crossingCode, uint32_t continuationCode, uint32_t &result, uint32_t &crossing)
{
    bool xa0 = false, xa1 = false, xb0 = false, xb1 = false, ca0 = false, ca1 = false, cb0 = false, cb1 = false;
    result = 1;
    crossing = 0;
    if (!decode(crossingCode, xa0, xa1, xb0, xb1) || !decode(continuationCode, ca0, ca1, cb0, cb1))
        return;   // never from an exact fetch: the line ends here
    // (ca0 / ca1 are the edges of the parallel line on the other side: not this line's)
    if (towardsNear)
    {
        // k = p - 1; pixel p + 1 is on the line with no crossing edge on its near side
        if (!cb1) { result = 1; crossing = 0; return; }                                        // p is not on the line: it ends at p + 1
        if (xb1 || xa1) { result = 2; crossing = crossingOf(xb1, xa1); return; }              // p's near side has a crossing edge: it ends at p
        if (!cb0) { result = 2; crossing = 0; return; }                                        // k is not on the line: it ends at p
        if (xb0 || xa0) { result = 3; crossing = crossingOf(xb0, xa0); return; }              // it ends at k, with k's crossing edges
        result = 0;                                                                              // on past k
        return;
    }
    // k = p; pixel p - 1 is on the line with no crossing edge on its far side yet looked at: the crossing edges at p - 1's far side are the edges of
    // k = p's near side
    if (xb0 || xa0) { result = 1; crossing = crossingOf(xb0, xa0); return; }                  // it ends at p - 1 with these crossing edges
    if (!cb0) { result = 1; crossing = 0; return; }                                            // p is not on the line: it ends at p - 1
    if (xb1 || xa1) { result = 2; crossing = crossingOf(xb1, xa1); return; }                  // it ends at p
    if (!cb1) { result = 2; crossing = 0; return; }                                            // p + 1 is not on the line: it ends at p
    result = 0;
}

std::vector<uint32_t> searchTexture()
{
    std::vector<uint32_t> t(static_cast<size_t>(kCodes) * kCodes, 0);
    for (uint32_t cont = 0; cont < kCodes; ++cont)
        for (uint32_t cross = 0; cross < kCodes; ++cross)
        {
            uint32_t nr = 0, nc = 0, fr = 0, fc = 0;
            searchStep(true, cross, cont, nr, nc);
            searchStep(false, cross, cont, fr, fc);
            t[static_cast<size_t>(cont) * kCodes + cross] = (fc << 24) | (nr << 16) | (nc << 8) | fr;   // A = far crossing, R = near result, G = near crossing, B = far result
        }
    return t;
}
}
}
