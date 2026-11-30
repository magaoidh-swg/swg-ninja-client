// no original counterpart: see Direct3d9SmaaReference.h.
// Direct3d9SmaaReference.cpp
//
// No code from any other project.
#include "Direct3d9SmaaReference.h"

#include <algorithm>
#include <cmath>

namespace Direct3d9
{
namespace smaa
{
namespace reference
{
namespace
{
    // a line's end found pixel by pixel (the definition the search texture encodes).  `line(q)`: pixel q (along the line) has the edge; `cross(q)`: the
    // crossing code at q's near side (1 below / right side, 2 above / left side).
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

    uint32_t crossingCode(bool below, bool above) { return (below ? 1u : 0u) | (above ? 2u : 0u); }

    // the area texture's texel for (codes, distances): R = above, G = below
    void areaAt(const std::vector<uint32_t> &table, uint32_t nearCode, uint32_t farCode, int d1, int d2, uint8_t &above, uint8_t &below)
    {
        const uint32_t t = table[static_cast<size_t>(farCode * kAreaSide + static_cast<uint32_t>(d2)) * kAreaWidth + nearCode * kAreaSide + static_cast<uint32_t>(d1)];
        above = static_cast<uint8_t>(channel(t, 2));
        below = static_cast<uint8_t>(channel(t, 1));
    }

    const std::vector<uint32_t> &generatedArea()
    {
        static const std::vector<uint32_t> table = areaTexture();
        return table;
    }

    // the search of the weight pass, as Direct3d9Smaa.hlsl does it: returns the end's position along the line and its crossing code.  Each step is one
    // bilinear fetch of the edge texture at pixels k, k + 1 along the line (weights 1/4, 3/4) and across it side 0, the row above / the column left
    // (weight 1/8), and side 1, the line's own row / column (7/8).  crossingEdge(q, side) / lineEdge(q, side): the edge channel across / along the line
    // at position q on that side (false past the image: the border reads transparent black)
    template <class CrossingEdge, class LineEdge>
    void shaderSearch(bool towardsNear, int pos, CrossingEdge crossingEdge, LineEdge lineEdge, const std::vector<uint32_t> &searchTable, int &end, uint32_t &crossing)
    {
        const int steps = static_cast<int>(kSearchSteps);
        end = towardsNear ? pos - (2 * steps - 1) : pos + 2 * steps;
        crossing = 0;
        for (int n = 0; n < steps; ++n)
        {
            const int pp = towardsNear ? pos - 2 * n : pos + 1 + 2 * n;
            const int k = towardsNear ? pp - 1 : pp;
            // the fetch: 1/32 (k, side 0), 3/32 (k + 1, side 0), 7/32 (k, side 1), 21/32 (k + 1, side 1)
            const uint32_t crossC = (crossingEdge(k, 0) ? 1u : 0u) + (crossingEdge(k + 1, 0) ? 3u : 0u) + (crossingEdge(k, 1) ? 7u : 0u) + (crossingEdge(k + 1, 1) ? 21u : 0u);
            const uint32_t contC = (lineEdge(k, 0) ? 1u : 0u) + (lineEdge(k + 1, 0) ? 3u : 0u) + (lineEdge(k, 1) ? 7u : 0u) + (lineEdge(k + 1, 1) ? 21u : 0u);
            const uint32_t t = searchTable[static_cast<size_t>(contC) * kCodes + crossC];
            const uint32_t result = channel(t, towardsNear ? 2 : 0), cr = channel(t, towardsNear ? 1 : 3);
            if (result != 0)
            {
                end = towardsNear ? pp + 2 - static_cast<int>(result) : pp - 2 + static_cast<int>(result);
                crossing = cr;
                return;
            }
        }
    }
}

float luma(float r, float g, float b)
{
    const float l = r * kLumaR + g * kLumaG + b * kLumaB;
    return std::min(std::max(l, 0.0f), 1.0f);
}

float luma(uint32_t word)
{
    return luma(static_cast<float>(channel(word, 2)) / 255.0f, static_cast<float>(channel(word, 1)) / 255.0f, static_cast<float>(channel(word, 0)) / 255.0f);
}

bool Edges::L(int x, int y) const
{
    return x >= 0 && y >= 0 && x < width && y < height && left[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] != 0;
}

bool Edges::T(int x, int y) const
{
    return x >= 0 && y >= 0 && x < width && y < height && top[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] != 0;
}

Edges edgesFromLuma(const std::vector<float> &lumaImage, int width, int height)
{
    Edges e;
    e.width = width;
    e.height = height;
    e.left.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 0);
    e.top.assign(e.left.size(), 0);
    auto L = [&](int x, int y) {
        return lumaImage[static_cast<size_t>(std::min(std::max(y, 0), height - 1)) * static_cast<size_t>(width) + static_cast<size_t>(std::min(std::max(x, 0), width - 1))];
    };
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
        {
            const float c = L(x, y);
            const float dl = std::fabs(c - L(x - 1, y)), dt = std::fabs(c - L(x, y - 1)), dr = std::fabs(c - L(x + 1, y)), db = std::fabs(c - L(x, y + 1));
            const float dll = std::fabs(L(x - 1, y) - L(x - 2, y)), dtt = std::fabs(L(x, y - 1) - L(x, y - 2));
            const float m = std::max(std::max(std::max(dl, dt), std::max(dr, db)), std::max(dll, dtt));
            const size_t i = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
            e.left[i] = (dl >= kThreshold && kLocalContrast * dl >= m) ? 1 : 0;
            e.top[i] = (dt >= kThreshold && kLocalContrast * dt >= m) ? 1 : 0;
        }
    return e;
}

Edges edges(const Image &image)
{
    std::vector<float> l(image.pixels.size());
    for (size_t i = 0; i < l.size(); ++i)
        l[i] = luma(image.pixels[i]);
    return edgesFromLuma(l, image.width, image.height);
}

Weights weights(const Edges &e)
{
    const std::vector<uint32_t> &table = generatedArea();
    Weights w;
    w.width = e.width;
    w.height = e.height;
    w.values.assign(static_cast<size_t>(e.width) * static_cast<size_t>(e.height), std::array<uint8_t, 4>{ { 0, 0, 0, 0 } });
    for (int y = 0; y < e.height; ++y)
        for (int x = 0; x < e.width; ++x)
        {
            std::array<uint8_t, 4> &o = w.values[static_cast<size_t>(y) * static_cast<size_t>(e.width) + static_cast<size_t>(x)];
            if (e.T(x, y))
            {
                auto line = [&](int q) { return e.T(q, y); };
                auto cross = [&](int q) { return crossingCode(e.L(q, y), e.L(q, y - 1)); };
                const End n = nearEnd(x, line, cross), f = farEnd(x, line, cross);
                areaAt(table, n.code, f.code, x - n.pos, f.pos - x, o[0], o[1]);
            }
            if (e.L(x, y))
            {
                auto line = [&](int q) { return e.L(x, q); };
                auto cross = [&](int q) { return crossingCode(e.T(x, q), e.T(x - 1, q)); };
                const End n = nearEnd(y, line, cross), f = farEnd(y, line, cross);
                areaAt(table, n.code, f.code, y - n.pos, f.pos - y, o[2], o[3]);
            }
        }
    return w;
}

Weights weightsAsShader(const Edges &e, const std::vector<uint32_t> &searchTable, const std::vector<uint32_t> &areaTable)
{
    Weights w;
    w.width = e.width;
    w.height = e.height;
    w.values.assign(static_cast<size_t>(e.width) * static_cast<size_t>(e.height), std::array<uint8_t, 4>{ { 0, 0, 0, 0 } });
    const int maxD = static_cast<int>(kMaxDistance);
    for (int y = 0; y < e.height; ++y)
        for (int x = 0; x < e.width; ++x)
        {
            std::array<uint8_t, 4> &o = w.values[static_cast<size_t>(y) * static_cast<size_t>(e.width) + static_cast<size_t>(x)];
            if (e.T(x, y))
            {
                // the horizontal line: across it the rows y - 1 (side 0) and y (side 1); crossing edges are left edges, the line's own top edges
                auto crossingEdge = [&](int q, int side) { return e.L(q, y - 1 + side); };
                auto lineEdge = [&](int q, int side) { return e.T(q, y - 1 + side); };
                int nearPos = 0, farPos = 0;
                uint32_t nearCross = 0, farCross = 0;
                shaderSearch(true, x, crossingEdge, lineEdge, searchTable, nearPos, nearCross);
                shaderSearch(false, x, crossingEdge, lineEdge, searchTable, farPos, farCross);
                areaAt(areaTable, nearCross, farCross, std::min(std::max(x - nearPos, 0), maxD), std::min(std::max(farPos - x, 0), maxD), o[0], o[1]);
            }
            if (e.L(x, y))
            {
                // the vertical line: across it the columns x - 1 (side 0) and x (side 1); crossing edges are top edges, the line's own left edges
                auto crossingEdge = [&](int q, int side) { return e.T(x - 1 + side, q); };
                auto lineEdge = [&](int q, int side) { return e.L(x - 1 + side, q); };
                int nearPos = 0, farPos = 0;
                uint32_t nearCross = 0, farCross = 0;
                shaderSearch(true, y, crossingEdge, lineEdge, searchTable, nearPos, nearCross);
                shaderSearch(false, y, crossingEdge, lineEdge, searchTable, farPos, farCross);
                areaAt(areaTable, nearCross, farCross, std::min(std::max(y - nearPos, 0), maxD), std::min(std::max(farPos - y, 0), maxD), o[2], o[3]);
            }
        }
    return w;
}

Image blend(const Image &image, const Weights &w)
{
    Image out = image;
    auto W = [&](int x, int y, int c) { return static_cast<float>(w.at(x, y)[static_cast<size_t>(c)]) / 255.0f; };
    for (int y = 0; y < image.height; ++y)
        for (int x = 0; x < image.width; ++x)
        {
            const float wt = W(x, y, 1), wl = W(x, y, 3);
            const float wb = y + 1 < image.height ? W(x, y + 1, 0) : 0.0f, wr = x + 1 < image.width ? W(x + 1, y, 2) : 0.0f;
            const bool horizontal = std::max(wl, wr) > std::max(wt, wb);
            const float wa = horizontal ? wl : wt, wbb = horizontal ? wr : wb;
            if (wa + wbb == 0.0f)
                continue;
            const uint32_t c = image.at(x, y);
            const uint32_t na = horizontal ? image.at(std::max(x - 1, 0), y) : image.at(x, std::max(y - 1, 0));
            const uint32_t nb = horizontal ? image.at(std::min(x + 1, image.width - 1), y) : image.at(x, std::min(y + 1, image.height - 1));
            uint32_t r = c & 0xFF000000u;
            for (int k = 0; k < 3; ++k)
            {
                const float v = static_cast<float>(channel(c, k)) / 255.0f * (1.0f - wa - wbb) + static_cast<float>(channel(na, k)) / 255.0f * wa +
                                static_cast<float>(channel(nb, k)) / 255.0f * wbb;
                r |= static_cast<uint32_t>(std::lround(std::min(std::max(v, 0.0f), 1.0f) * 255.0f)) << (8 * k);
            }
            out.pixels[static_cast<size_t>(y) * static_cast<size_t>(image.width) + static_cast<size_t>(x)] = r;
        }
    return out;
}

Image run(const Image &image) { return blend(image, weights(edges(image))); }

std::vector<uint32_t> edgeTexels(const Edges &e)
{
    std::vector<uint32_t> t(e.left.size(), 0);
    for (size_t i = 0; i < t.size(); ++i)
        t[i] = (e.left[i] ? 0x00FF0000u : 0u) | (e.top[i] ? 0x0000FF00u : 0u);
    return t;
}

std::vector<uint32_t> weightTexels(const Weights &w)
{
    std::vector<uint32_t> t(w.values.size(), 0);
    for (size_t i = 0; i < t.size(); ++i)
    {
        const std::array<uint8_t, 4> &v = w.values[i];
        t[i] = (static_cast<uint32_t>(v[3]) << 24) | (static_cast<uint32_t>(v[0]) << 16) | (static_cast<uint32_t>(v[1]) << 8) | static_cast<uint32_t>(v[2]);
    }
    return t;
}
}
}
}
