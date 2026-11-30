// smaa_unit_test.cpp -- the known answers of SMAA 1x's generated tables and of the CPU reference of
// its three passes (src/client/graphics/Direct3d9/Direct3d9SmaaTables.h, Direct3d9SmaaReference.h).  No GPU.
//
// Every expectation comes from outside the code under test: the definitions of the generated textures worked out by hand (the area of the revectorised
// line: MLAA's trapezoids), by brute force (the search: the line's end found pixel by pixel), and the numbers an earlier Vulkan renderer's SMAA measured
// on the same pictures.
//   parameters   the C++ values of Direct3d9SmaaParameters.h
//   area         Z, L, U, Z' shapes by hand, none / both = 0, symmetry, the total of a Z line, every texel = round(area * 255); Z(0,0) 32 / 32, L(0,9) 115,
//                U(0,0) 64, as measured before
//   search       the search texture against the pixel-by-pixel search on 400 random edge rows (borders, the 32 pixel limit): 32,401 searches, 337 at the
//                limit, 0 differ (the earlier numbers)
//   shader       the weight pass as the shader computes it (one bilinear fetch a step, decoded by the search texture) equals the definition's on the
//                synthetic picture, the half planes and 300 random edge images; a damaged search texture is caught (the self-check's negative case)
//   model        the reference on four half planes (the error against the exact coverage falls, as measured before: 0.0363 -> 0.0068, 0.0365 -> 0.0107,
//                0.0350 -> 0.0144, 0.0293 -> 0.0087; no pixel moved past half way), on a low-contrast texture (unchanged), on the 128 x 96 synthetic
//                picture (920 edges, 661 weighted pixels, as before); the luma steps' distance from the threshold (the GPU's rounding must not flip an edge)
//   blend        blend() by hand on literal values: horizontal, vertical, a tie; rounding, alpha, untouched neighbours; the 568 pixels measured before
//   texels       the packing of the edge and weight textures
//   dxv_sm_unit_test      Exit: 0 pass, 1 fail.
// New test code.  Not part of the product.
#include "Direct3d9SmaaReference.h"
#include "Direct3d9SmaaTables.h"
#include "SmaaPictures.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

using namespace Direct3d9::smaa;
using namespace Direct3d9::smaa::reference;
using namespace smaaTest;

namespace
{
int g_failures = 0;

#define CHECK(cond, ...)                                  \
    do                                                    \
    {                                                     \
        if (!(cond))                                      \
        {                                                 \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__); \
            std::printf(__VA_ARGS__);                     \
            std::printf("\n");                            \
            ++g_failures;                                 \
        }                                                 \
    } while (0)

bool approx(double a, double b) { return std::fabs(a - b) < 1e-9; }

uint32_t crossingCode(bool below, bool above) { return (below ? 1u : 0u) | (above ? 2u : 0u); }

// the line's ends found pixel by pixel (the definition the search texture encodes; the same walk as the reference's, written again here for the rows)
struct End
{
    int pos;
    uint32_t code;
};
template <class Line, class Cross> End nearEnd(int pos, Line line, Cross cross)
{
    const int limit = pos - (2 * static_cast<int>(kSearchSteps) - 1);
    for (int q = pos;; --q)
    {
        if (const uint32_t c = cross(q))
            return { q, c };
        if (q == limit)
            return { q, 0 };
        if (!line(q - 1))
            return { q, 0 };
    }
}
template <class Line, class Cross> End farEnd(int pos, Line line, Cross cross)
{
    const int limit = pos + 2 * static_cast<int>(kSearchSteps);
    for (int q = pos;; ++q)
    {
        if (const uint32_t c = cross(q + 1))
            return { q, c };
        if (!line(q + 1))
            return { q, 0 };
        if (q + 1 == limit)
            return { q + 1, 0 };
    }
}

// ---- parameters ---------------------------------------------------------------------------------------------------------------------------------------
void testParameters()
{
    CHECK(kThreshold == 0.1f && kLocalContrast == 2.0f, "threshold %.9g, local contrast %.9g (0.1, 2)", kThreshold, kLocalContrast);
    CHECK(kLumaR == 0.2126f && kLumaG == 0.7152f && kLumaB == 0.0722f, "luma weights %.9g %.9g %.9g (Rec. 709)", kLumaR, kLumaG, kLumaB);
    CHECK(kSearchSteps == 16 && kMaxDistance == 32 && kAreaSide == 33 && kAreaWidth == 132 && kAreaHeight == 132 && kCodes == 33, "sizes");
    std::printf("  parameters: threshold %.2f, local contrast %.1f, search %u steps (%u pixels each way), area %ux%u, search %ux%u\n", kThreshold, kLocalContrast,
                kSearchSteps, kMaxDistance, kAreaWidth, kAreaHeight, kCodes, kCodes);
}

// ---- area ---------------------------------------------------------------------------------------------------------------------------------------------
void testArea()
{
    double up = 0, down = 0;
    // Z: crossing below at the near end, above at the far end, a line of one pixel: two triangles of 1/2 x 1/2 / 2
    area(1, 2, 0, 0, up, down);
    CHECK(approx(up, 0.125) && approx(down, 0.125), "area Z(0,0): %.6f %.6f (0.125 0.125)", up, down);
    // L: crossing below at the near end only, a line of 10: the line from -1/2 at 0 to 0 at 5; pixel 0 has the trapezoid (0.5 + 0.4) / 2 below,
    // pixel 4 0.05, 5.. none
    area(1, 0, 0, 9, up, down);
    CHECK(approx(up, 0.0) && approx(down, 0.45), "area L(0,9): %.6f %.6f (0 0.45)", up, down);
    area(1, 0, 4, 5, up, down);
    CHECK(approx(up, 0.0) && approx(down, 0.05), "area L(4,5): %.6f %.6f (0 0.05)", up, down);
    area(1, 0, 6, 3, up, down);
    CHECK(approx(up, 0.0) && approx(down, 0.0), "area L(6,3): %.6f %.6f (0 0)", up, down);
    // U: below at both ends, one pixel: 1/8 from each half, all below
    area(1, 1, 0, 0, up, down);
    CHECK(approx(up, 0.0) && approx(down, 0.25), "area U(0,0): %.6f %.6f (0 0.25)", up, down);
    // above at the near end, below at the far end, a line of 4: pixel 1 has [1, 2] of the line from +1/2 at 0 to 0 at 2: (0.25 + 0) / 2 above
    area(2, 1, 1, 2, up, down);
    CHECK(approx(up, 0.125) && approx(down, 0.0), "area Z'(1,2): %.6f %.6f (0.125 0)", up, down);
    // none / both: no slope, no area
    for (uint32_t c1 : { 0u, 3u })
        for (uint32_t c2 : { 0u, 3u })
        {
            area(c1, c2, 3, 4, up, down);
            CHECK(up == 0.0 && down == 0.0, "area (%u,%u) not 0", c1, c2);
        }
    // symmetry (the far end seen as the near one) and the total of a Z line of length d (two triangles d/2 x 1/2 / 2 = d / 8 on each side)
    for (uint32_t c1 = 0; c1 < 4; ++c1)
        for (uint32_t c2 = 0; c2 < 4; ++c2)
            for (uint32_t d1 = 0; d1 < kAreaSide; d1 += 3)
                for (uint32_t d2 = 0; d2 < kAreaSide; d2 += 5)
                {
                    double u1 = 0, w1 = 0, u2 = 0, w2 = 0;
                    area(c1, c2, d1, d2, u1, w1);
                    area(c2, c1, d2, d1, u2, w2);
                    CHECK(approx(u1, u2) && approx(w1, w2), "area symmetry (%u,%u,%u,%u)", c1, c2, d1, d2);
                }
    for (uint32_t d = 1; d <= kAreaSide; d += 4)
    {
        double su = 0, sd = 0;
        for (uint32_t d1 = 0; d1 < d; ++d1)
        {
            area(1, 2, d1, d - 1 - d1, up, down);
            su += up;
            sd += down;
        }
        CHECK(approx(su, d / 8.0) && approx(sd, d / 8.0), "area Z total of length %u: %.6f %.6f (%.6f)", d, su, sd, d / 8.0);
    }
    // the texture: the 8 bit values of the definition
    const std::vector<uint32_t> at = areaTexture();
    CHECK(at.size() == static_cast<size_t>(kAreaWidth) * kAreaHeight, "area texture size %zu", at.size());
    uint64_t wrongTexels = 0;
    for (uint32_t c1 = 0; c1 < 4; ++c1)
        for (uint32_t c2 = 0; c2 < 4; ++c2)
            for (uint32_t d1 = 0; d1 < kAreaSide; ++d1)
                for (uint32_t d2 = 0; d2 < kAreaSide; ++d2)
                {
                    area(c1, c2, d1, d2, up, down);
                    const uint32_t t = at[static_cast<size_t>(c2 * kAreaSide + d2) * kAreaWidth + c1 * kAreaSide + d1];
                    if (channel(t, 2) != static_cast<uint32_t>(std::lround(up * 255)) || channel(t, 1) != static_cast<uint32_t>(std::lround(down * 255)) ||
                        channel(t, 0) != 0 || channel(t, 3) != 255)
                        ++wrongTexels;
                }
    CHECK(wrongTexels == 0, "area texture: %llu texels are not round(area * 255)", static_cast<unsigned long long>(wrongTexels));
    const uint32_t z = at[static_cast<size_t>(2 * kAreaSide) * kAreaWidth + kAreaSide];   // near code 1, far code 2, d1 = d2 = 0
    const uint32_t l = at[static_cast<size_t>(9) * kAreaWidth + kAreaSide];               // near 1, far 0, d1 0, d2 9
    const uint32_t u = at[static_cast<size_t>(kAreaSide) * kAreaWidth + kAreaSide];       // near 1, far 1, 0, 0
    std::printf("  area texture %ux%u: Z(0,0) %u / %u, L(0,9) below %u, U(0,0) below %u (of 255)\n", kAreaWidth, kAreaHeight, channel(z, 2), channel(z, 1),
                channel(l, 1), channel(u, 1));
    CHECK(channel(z, 2) == 32 && channel(z, 1) == 32 && channel(l, 1) == 115 && channel(u, 1) == 64, "area texture shapes differ from the expected (Z 32/32, L 115, U 64)");
}

// ---- search -------------------------------------------------------------------------------------------------------------------------------------------
// The search texture against the pixel-by-pixel search: random rows of a line's edges and of crossing edges above and below it, every pixel of the
// line searched both ways by the steps the program makes (one code per channel from the four texels of a step; outside the image every edge is 0) and
// by the definition.  `rng` goes on to the low-contrast texture afterwards (the order of the earlier measurement, so its numbers hold).
void testSearch(std::mt19937 &rng)
{
    const std::vector<uint32_t> st = searchTexture();
    CHECK(st.size() == static_cast<size_t>(kCodes) * kCodes, "search texture size %zu", st.size());
    uint64_t searched = 0, wrong = 0, limitHits = 0;
    for (int trial = 0; trial < 400; ++trial)
    {
        const int n = 96;
        const double pLine = trial % 4 == 0 ? 0.97 : 0.8, pCross = trial % 3 == 0 ? 0.02 : 0.15;
        std::bernoulli_distribution line(pLine), cross(pCross);
        std::vector<uint8_t> T(n), Ra(n), Rb(n), Ta(n);
        for (int i = 0; i < n; ++i)
        {
            T[i] = line(rng);
            Ra[i] = cross(rng);
            Rb[i] = cross(rng);
            Ta[i] = line(rng);
        }
        auto get = [&](const std::vector<uint8_t> &v, int i) { return (i >= 0 && i < n) ? v[static_cast<size_t>(i)] != 0 : false; };
        for (int x = 0; x < n; ++x)
        {
            if (!T[static_cast<size_t>(x)])
                continue;
            ++searched;
            auto lineAt = [&](int q) { return get(T, q); };
            auto crossAt = [&](int q) { return crossingCode(get(Rb, q), get(Ra, q)); };
            const End en = nearEnd(x, lineAt, crossAt), ef = farEnd(x, lineAt, crossAt);
            if (x - en.pos == static_cast<int>(2 * kSearchSteps - 1) || ef.pos - x == static_cast<int>(2 * kSearchSteps))
                ++limitHits;
            // the program's steps
            auto codes = [&](int k, uint32_t &crossC, uint32_t &contC) {
                crossC = (get(Ra, k) ? 1u : 0u) + (get(Ra, k + 1) ? 3u : 0u) + (get(Rb, k) ? 7u : 0u) + (get(Rb, k + 1) ? 21u : 0u);
                contC = (get(Ta, k) ? 1u : 0u) + (get(Ta, k + 1) ? 3u : 0u) + (get(T, k) ? 7u : 0u) + (get(T, k + 1) ? 21u : 0u);
            };
            int pn = x - (2 * static_cast<int>(kSearchSteps) - 1);
            uint32_t cn = 0;
            for (uint32_t s = 0; s < kSearchSteps; ++s)
            {
                const int p = x - 2 * static_cast<int>(s);
                uint32_t a = 0, b = 0;
                codes(p - 1, a, b);
                const uint32_t t = st[static_cast<size_t>(b) * kCodes + a];
                const uint32_t result = channel(t, 2), crossing = channel(t, 1);
                if (result)
                {
                    pn = p + 2 - static_cast<int>(result);
                    cn = crossing;
                    break;
                }
            }
            int pf = x + 2 * static_cast<int>(kSearchSteps);
            uint32_t cf = 0;
            for (uint32_t s = 0; s < kSearchSteps; ++s)
            {
                const int p = x + 1 + 2 * static_cast<int>(s);
                uint32_t a = 0, b = 0;
                codes(p, a, b);
                const uint32_t t = st[static_cast<size_t>(b) * kCodes + a];
                const uint32_t result = channel(t, 0), crossing = channel(t, 3);
                if (result)
                {
                    pf = p - 2 + static_cast<int>(result);
                    cf = crossing;
                    break;
                }
            }
            if (pn != en.pos || cn != en.code || pf != ef.pos || cf != ef.code)
            {
                if (wrong < 5)
                    std::printf("  search mismatch at %d: near %d/%u (definition %d/%u), far %d/%u (definition %d/%u)\n", x, pn, cn, en.pos, en.code, pf, cf, ef.pos, ef.code);
                ++wrong;
            }
        }
    }
    std::printf("  search texture %ux%u against the pixel-by-pixel search: %llu searches (%llu at the length limit), %llu differ\n", kCodes, kCodes,
                static_cast<unsigned long long>(searched), static_cast<unsigned long long>(limitHits), static_cast<unsigned long long>(wrong));
    CHECK(wrong == 0, "search texture: %llu of %llu searches differ from the definition", static_cast<unsigned long long>(wrong), static_cast<unsigned long long>(searched));
    CHECK(searched == 32401 && limitHits == 337, "search: %llu searches, %llu at the limit (expected 32,401 and 337)", static_cast<unsigned long long>(searched),
          static_cast<unsigned long long>(limitHits));
}

// ---- the weight pass as the shader computes it ---------------------------------------------------------------------------------------------------------
uint64_t weightDifferences(const Weights &a, const Weights &b)
{
    uint64_t n = 0;
    for (size_t i = 0; i < a.values.size() && i < b.values.size(); ++i)
        n += a.values[i] != b.values[i] ? 1 : 0;
    return n + (a.values.size() != b.values.size() ? 1 : 0);
}

void testShaderWeights()
{
    const std::vector<uint32_t> st = searchTexture(), at = areaTexture();
    // the synthetic picture and the half planes
    {
        const Edges e = edges(syntheticPicture(128, 96));
        const uint64_t d = weightDifferences(weights(e), weightsAsShader(e, st, at));
        std::printf("  weight pass as the shader computes it, synthetic picture 128x96: %llu pixels differ from the definition\n", static_cast<unsigned long long>(d));
        CHECK(d == 0, "weightsAsShader differs from weights on the synthetic picture in %llu pixels", static_cast<unsigned long long>(d));
    }
    for (const double slope : { 2.0 / 11.0, 0.37, 1.0 / 25.0, 3.1 })
    {
        std::vector<double> cov;
        const Edges e = edges(halfPlane(slope, 96, 64, cov));
        const uint64_t d = weightDifferences(weights(e), weightsAsShader(e, st, at));
        CHECK(d == 0, "weightsAsShader differs from weights on the half plane of slope %.3f in %llu pixels", slope, static_cast<unsigned long long>(d));
    }
    // random edge images: sizes from 1 x 1, densities from sparse to nearly full (long lines that reach the search limit)
    std::mt19937 rng(20261130u);
    uint64_t pixels = 0, weighted = 0, differ = 0;
    for (int trial = 0; trial < 300; ++trial)
    {
        Edges e;
        e.width = 1 + static_cast<int>(rng() % (trial < 20 ? 4u : 90u));
        e.height = 1 + static_cast<int>(rng() % (trial < 20 ? 4u : 70u));
        const double pLeft = (trial % 5 == 0) ? 0.95 : (trial % 5 == 1) ? 0.03 : 0.3, pTop = (trial % 7 == 0) ? 0.97 : (trial % 7 == 1) ? 0.02 : 0.35;
        std::bernoulli_distribution left(pLeft), top(pTop);
        e.left.resize(static_cast<size_t>(e.width) * e.height);
        e.top.resize(e.left.size());
        for (size_t i = 0; i < e.left.size(); ++i)
        {
            e.left[i] = left(rng) ? 1 : 0;
            e.top[i] = top(rng) ? 1 : 0;
        }
        const Weights a = weights(e), b = weightsAsShader(e, st, at);
        const uint64_t d = weightDifferences(a, b);
        if (d && differ == 0)
            std::printf("  first difference: random edge image %d (%dx%d)\n", trial, e.width, e.height);
        differ += d;
        pixels += a.values.size();
        for (const auto &v : a.values)
            weighted += (v[0] | v[1] | v[2] | v[3]) ? 1 : 0;
    }
    std::printf("  weight pass as the shader computes it, 300 random edge images: %llu pixels (%llu weighted), %llu differ from the definition\n",
                static_cast<unsigned long long>(pixels), static_cast<unsigned long long>(weighted), static_cast<unsigned long long>(differ));
    CHECK(differ == 0 && weighted > 10000, "weightsAsShader differs from weights in %llu pixels of the random edge images (%llu weighted)", static_cast<unsigned long long>(differ),
          static_cast<unsigned long long>(weighted));
    // a damaged search texture (every step "goes on": the decode a too coarse bilinear filter would give) is caught on the synthetic picture
    {
        std::vector<uint32_t> damaged = st;
        for (uint32_t &t : damaged)
            t &= 0xFF00FF00u;   // both results 0
        const Edges e = edges(syntheticPicture(128, 96));
        const uint64_t d = weightDifferences(weights(e), weightsAsShader(e, damaged, at));
        std::printf("  a damaged search texture: %llu pixels of the synthetic picture differ (must be many)\n", static_cast<unsigned long long>(d));
        CHECK(d > 100, "a damaged search texture changed only %llu pixels", static_cast<unsigned long long>(d));
    }
}

// ---- the reference on pictures -------------------------------------------------------------------------------------------------------------------------
void testModel(std::mt19937 &rng)
{
    // the half planes: the error against the exact coverage falls (the earlier measurement's numbers, 4 decimals)
    const double slopes[] = { 2.0 / 11.0, 0.37, 1.0 / 25.0, 3.1 };
    const double expected[][2] = { { 0.0363, 0.0068 }, { 0.0365, 0.0107 }, { 0.0350, 0.0144 }, { 0.0293, 0.0087 } };
    for (int s = 0; s < 4; ++s)
    {
        const double slope = slopes[s];
        std::vector<double> cov;
        const Image img = halfPlane(slope, 96, 64, cov);
        const Image out = run(img);
        double e0 = 0, e1 = 0;
        uint64_t n = 0, solidChanged = 0;
        for (size_t i = 0; i < cov.size(); ++i)
        {
            const double a = channel(img.pixels[i], 1) / 255.0, b = channel(out.pixels[i], 1) / 255.0;
            // a pixel the line does not cross may still be next to a stair-step: SMAA shades it from the reconstructed line, like the reference does at
            // 16 x 16; count only what changes it by more than half
            if ((cov[i] == 0.0 || cov[i] == 1.0) && std::fabs(b - cov[i]) > 0.5)
                ++solidChanged;
            e0 += (a - cov[i]) * (a - cov[i]);
            e1 += (b - cov[i]) * (b - cov[i]);
            ++n;
        }
        e0 = std::sqrt(e0 / n);
        e1 = std::sqrt(e1 / n);
        std::printf("  reference, half plane of slope %.3f: RMS against the exact coverage %.4f aliased, %.4f with SMAA (%.2f); pixels moved over half way: %llu\n", slope,
                    e0, e1, e1 / e0, static_cast<unsigned long long>(solidChanged));
        CHECK(e1 < 0.6 * e0, "reference: SMAA does not lower the error of the half plane of slope %.3f (%.4f -> %.4f)", slope, e0, e1);
        CHECK(solidChanged == 0, "reference: %llu pixels moved past half way", static_cast<unsigned long long>(solidChanged));
        CHECK(std::fabs(e0 - expected[s][0]) < 5e-5 && std::fabs(e1 - expected[s][1]) < 5e-5, "reference: slope %.3f gives %.4f -> %.4f, expected %.4f -> %.4f", slope, e0, e1,
              expected[s][0], expected[s][1]);
    }
    // a low-contrast texture (steps of at most 10 levels: under the threshold): untouched
    {
        Image img;
        img.width = 64;
        img.height = 48;
        std::uniform_int_distribution<int> v(100, 110);
        for (int i = 0; i < img.width * img.height; ++i)
        {
            const int g = v(rng);
            img.pixels.push_back(rgb(g, g, g));
        }
        CHECK(run(img).pixels == img.pixels, "reference: a low-contrast texture changed");
    }
    // the synthetic picture: the earlier measurement's counts
    {
        const Image pic = syntheticPicture(128, 96);
        const Edges e = edges(pic);
        const Weights w = weights(e);
        const Image b = blend(pic, w);
        uint64_t edgeCount = 0, weightedPixels = 0, changed = 0, unweightedChanged = 0;
        for (size_t i = 0; i < e.left.size(); ++i)
            edgeCount += static_cast<uint64_t>(e.left[i]) + e.top[i];
        for (int y = 0; y < pic.height; ++y)
            for (int x = 0; x < pic.width; ++x)
            {
                const std::array<uint8_t, 4> &v = w.at(x, y);
                weightedPixels += (v[0] | v[1] | v[2] | v[3]) ? 1 : 0;
                // the weights that reach this pixel: its own top / left, the bottom one of the pixel below, the right one of the pixel right
                const bool reached = v[1] || v[3] || (y + 1 < pic.height && w.at(x, y + 1)[0]) || (x + 1 < pic.width && w.at(x + 1, y)[2]);
                const bool differs = b.at(x, y) != pic.at(x, y);
                changed += differs ? 1 : 0;
                unweightedChanged += (differs && !reached) ? 1 : 0;
            }
        std::printf("  reference, the synthetic picture 128x96: %llu edges, %llu pixels with weights, the blend changes %llu pixels (%llu without a weight)\n",
                    static_cast<unsigned long long>(edgeCount), static_cast<unsigned long long>(weightedPixels), static_cast<unsigned long long>(changed),
                    static_cast<unsigned long long>(unweightedChanged));
        CHECK(edgeCount == 920 && weightedPixels == 661, "reference: %llu edges, %llu weighted pixels (expected 920, 661)", static_cast<unsigned long long>(edgeCount),
              static_cast<unsigned long long>(weightedPixels));
        CHECK(unweightedChanged == 0 && changed > 0, "reference: the blend changed %llu pixels that no weight reaches", static_cast<unsigned long long>(unweightedChanged));
        CHECK(changed == 568, "reference: the blend changed %llu pixels (expected 568)", static_cast<unsigned long long>(changed));
        // How far every comparison of the edge pass is from a tie (the GPU's rounding must not flip an edge): the luma steps against the
        // threshold, and the local contrast rule's 2 * step against the largest step around
        double thresholdMargin = 1.0, contrastMargin = 1.0;
        auto L = [&](int x, int y) { return luma(pic.at(std::min(std::max(x, 0), pic.width - 1), std::min(std::max(y, 0), pic.height - 1))); };
        for (int y = 0; y < pic.height; ++y)
            for (int x = 0; x < pic.width; ++x)
            {
                const float c = L(x, y);
                const float dl = std::fabs(c - L(x - 1, y)), dt = std::fabs(c - L(x, y - 1)), dr = std::fabs(c - L(x + 1, y)), db = std::fabs(c - L(x, y + 1));
                const float dll = std::fabs(L(x - 1, y) - L(x - 2, y)), dtt = std::fabs(L(x, y - 1) - L(x, y - 2));
                const float m = std::max(std::max(std::max(dl, dt), std::max(dr, db)), std::max(dll, dtt));
                for (const float d : { dl, dt })
                {
                    thresholdMargin = std::min(thresholdMargin, std::fabs(static_cast<double>(d) - kThreshold));
                    if (d >= kThreshold)
                        contrastMargin = std::min(contrastMargin, std::fabs(kLocalContrast * static_cast<double>(d) - m));
                }
            }
        std::printf("  the synthetic picture's edge decisions: closest luma step to the threshold %.6f away, closest local contrast decision %.6f away\n", thresholdMargin,
                    contrastMargin);
        CHECK(thresholdMargin > 1e-4 && contrastMargin > 1e-4, "the synthetic picture has an edge decision within 1e-4 of a tie (%.3g, %.3g)", thresholdMargin, contrastMargin);
    }
}

// ---- the blend by hand ---------------------------------------------------------------------------------------------------------------------------------
// Known answers of blend() with literal values worked out by hand: the weight channels it reads, the dominant direction (a tie is
// vertical), rounding to the nearest level (not truncation), alpha kept, and pixels no weight reaches bit equal.  This function is the reference
// for the GPU's blend, so its rounding is pinned here.
Weights emptyWeights(int w, int h)
{
    Weights wt;
    wt.width = w;
    wt.height = h;
    wt.values.assign(static_cast<size_t>(w) * static_cast<size_t>(h), std::array<uint8_t, 4>{ { 0, 0, 0, 0 } });
    return wt;
}

void testBlend()
{
    // horizontal: 3 x 1, the middle pixel (black, alpha 0x80) takes 128 / 255 (A of its own texel: right of its left edge) from its left neighbour
    // (1, 255, 100): red 1 * 128 / 255 = 0.502 -> 1 (truncation would give 0), green 128, blue 100 * 128 / 255 = 50.2 -> 50, alpha kept
    {
        Image img;
        img.width = 3;
        img.height = 1;
        img.pixels = { rgb(1, 255, 100), 0x80000000u, 0xFF123456u };
        Weights w = emptyWeights(3, 1);
        w.values[1][3] = 128;
        const Image out = blend(img, w);
        CHECK(out.pixels[1] == 0x80018032u, "blend, horizontal by hand: 0x%08x (0x80018032)", out.pixels[1]);
        CHECK(out.pixels[0] == img.pixels[0] && out.pixels[2] == img.pixels[2], "blend, horizontal by hand: a pixel without weights changed");
    }
    // vertical: 1 x 3, the middle pixel (200, 200, 200) takes 64 / 255 from above (black; G of its own texel) and 191 / 255 from below (255, 0, 10; R of
    // the pixel below): none of its own colour is left: red 191, green 0, blue 10 * 191 / 255 = 7.49 -> 7
    {
        Image img;
        img.width = 1;
        img.height = 3;
        img.pixels = { rgb(0, 0, 0), rgb(200, 200, 200), rgb(255, 0, 10) };
        Weights w = emptyWeights(1, 3);
        w.values[1][1] = 64;
        w.values[2][0] = 191;
        const Image out = blend(img, w);
        CHECK(out.pixels[1] == rgb(191, 0, 7), "blend, vertical by hand: 0x%08x (0x%08x)", out.pixels[1], rgb(191, 0, 7));
        CHECK(out.pixels[0] == img.pixels[0] && out.pixels[2] == img.pixels[2], "blend, vertical by hand: a pixel without weights changed");
    }
    // a tie (left weight = top weight) is vertical: 3 x 3, black middle pixel, red on its left, green above it, both weights 100 / 255 -> (0, 100, 0)
    {
        Image img;
        img.width = 3;
        img.height = 3;
        img.pixels.assign(9, rgb(0, 0, 0));
        img.pixels[3] = rgb(255, 0, 0);
        img.pixels[1] = rgb(0, 255, 0);
        Weights w = emptyWeights(3, 3);
        w.values[4][1] = 100;
        w.values[4][3] = 100;
        const Image out = blend(img, w);
        CHECK(out.pixels[4] == rgb(0, 100, 0), "blend, a tie by hand: 0x%08x (0x%08x: vertical)", out.pixels[4], rgb(0, 100, 0));
    }
    std::printf("  blend by hand: horizontal, vertical, a tie (rounding, alpha, untouched neighbours)\n");
}

// ---- texels -------------------------------------------------------------------------------------------------------------------------------------------
void testTexels()
{
    Edges e;
    e.width = 2;
    e.height = 1;
    e.left = { 1, 0 };
    e.top = { 1, 1 };
    const std::vector<uint32_t> et = edgeTexels(e);
    CHECK(et.size() == 2 && et[0] == 0x00FFFF00u && et[1] == 0x0000FF00u, "edge texels 0x%08x 0x%08x", et.size() > 0 ? et[0] : 0u, et.size() > 1 ? et[1] : 0u);
    Weights w;
    w.width = 1;
    w.height = 1;
    w.values = { { { 0x11, 0x22, 0x33, 0x44 } } };
    const std::vector<uint32_t> wt = weightTexels(w);
    CHECK(wt.size() == 1 && wt[0] == 0x44112233u, "weight texel 0x%08x (0x44112233: A = right, R = above, G = below, B = left)", wt.empty() ? 0u : wt[0]);
    // the luma of a word and of floats agree, and are clamped
    CHECK(luma(rgb(255, 255, 255)) == luma(1.0f, 1.0f, 1.0f) && luma(2.0f, 2.0f, 2.0f) == 1.0f && luma(-1.0f, 0.0f, 0.0f) == 0.0f, "luma clamping");
}
}

int main()
{
    std::printf("dxv_sm_unit: SMAA 1x tables and CPU reference\n");
    testParameters();
    testArea();
    std::mt19937 rng(7u);
    testSearch(rng);
    testShaderWeights();
    testModel(rng);
    testBlend();
    testTexels();
    if (g_failures)
    {
        std::printf("dxv_sm_unit: %d check(s) FAILED\n", g_failures);
        return 1;
    }
    std::printf("dxv_sm_unit: PASS\n");
    return 0;
}
