// SmaaPictures.h -- the synthetic pictures of the SMAA tests (tests/dxvk-visuals/smaa).
//
// New test code; the pictures keep the same shapes, colours and random seeds as an earlier Vulkan renderer's SMAA tests, so the counts measured
// there (920 edges, 661 weighted pixels on the 128 x 96 picture; the half planes' errors) can be compared.  Not part of the product.
#pragma once

#include "Direct3d9SmaaReference.h"

#include <cstdint>
#include <random>
#include <vector>

namespace smaaTest
{
using Direct3d9::smaa::reference::Image;

struct Pt
{
    double x, y;
};

// point inside a convex polygon (either winding)
inline bool insidePoly(const std::vector<Pt> &p, double x, double y)
{
    bool pos = false, neg = false;
    for (size_t i = 0; i < p.size(); ++i)
    {
        const Pt a = p[i], b = p[(i + 1) % p.size()];
        const double e = (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
        pos |= e > 0;
        neg |= e < 0;
    }
    return !(pos && neg);
}

// the exact coverage of a pixel (32 x 32 points)
inline double coverageOf(const std::vector<Pt> &p, int px, int py)
{
    int hit = 0;
    for (int j = 0; j < 32; ++j)
        for (int i = 0; i < 32; ++i)
            hit += insidePoly(p, px + (i + 0.5) / 32.0, py + (j + 0.5) / 32.0) ? 1 : 0;
    return hit / 1024.0;
}

inline uint32_t rgb(int r, int g, int b)
{
    return 0xFF000000u | (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(b);
}

// the picture of the passes test: a low-contrast textured background (steps far under the threshold), aliased polygons of
// several slopes and colours (two through the border), a one pixel bar and a high-contrast checker
inline Image syntheticPicture(int w, int h)
{
    Image img;
    img.width = w;
    img.height = h;
    img.pixels.resize(static_cast<size_t>(w) * static_cast<size_t>(h));
    std::mt19937 rng(20261116u);
    std::uniform_int_distribution<int> noise(-5, 5);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const int v = 128 + noise(rng);
            img.pixels[static_cast<size_t>(y) * w + x] = rgb(v, v - 4, v + 6);
        }
    struct Shape
    {
        std::vector<Pt> p;
        uint32_t c;
    };
    const Shape shapes[] = {
        { { { 6.2, 8.4 }, { 58.3, 15.1 }, { 51.7, 41.6 }, { 9.1, 30.2 } }, rgb(30, 30, 40) },          // shallow and steep slopes, dark
        { { { 70.4, 6.3 }, { 121.6, 52.2 }, { 74.2, 40.7 } }, rgb(240, 236, 220) },                    // bright triangle
        { { { 14.6, 52.3 }, { 44.1, 60.8 }, { 37.3, 88.9 }, { 8.8, 79.4 } }, rgb(200, 40, 30) },      // red quad
        { { { 96.3, 62.0 }, { 140.0, 70.4 }, { 140.0, 100.0 }, { 104.6, 100.0 } }, rgb(40, 190, 70) },  // green, through the right and bottom border
        { { { -4.0, 40.0 }, { 5.6, 44.4 }, { 3.2, 66.0 }, { -4.0, 66.0 } }, rgb(20, 20, 20) },         // through the left border
    };
    for (const Shape &s : shapes)
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                if (insidePoly(s.p, x + 0.5, y + 0.5))
                    img.pixels[static_cast<size_t>(y) * w + x] = s.c;
    // (the bar and the checker sit at fixed places of the 128 x 96 picture: at other sizes only their part inside the image is drawn)
    for (int x = 50; x < 90 && x < w && 70 < h; ++x)
        img.pixels[static_cast<size_t>(70) * w + x] = rgb(250, 250, 250);   // a one pixel bar
    for (int y = 76; y < 92 && y < h; ++y)
        for (int x = 60; x < 76 && x < w; ++x)
            img.pixels[static_cast<size_t>(y) * w + x] = (((x / 2) + (y / 2)) & 1) ? rgb(250, 250, 250) : rgb(10, 10, 10);
    return img;
}

// white below / right of a line on black, point sampled at the pixel centres, and its exact coverage (16 x 16 points): the half plane
// y > 20 + slope * (x - 10) for slope < 1, x > 48 + (y - 32) / slope otherwise
inline Image halfPlane(double slope, int w, int h, std::vector<double> &coverage)
{
    Image img;
    img.width = w;
    img.height = h;
    img.pixels.resize(static_cast<size_t>(w) * static_cast<size_t>(h));
    coverage.assign(img.pixels.size(), 0.0);
    auto inside = [&](double x, double y) { return slope < 1.0 ? y > 20.0 + slope * (x - 10.0) : x > 48.0 + (y - 32.0) / slope; };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            img.pixels[static_cast<size_t>(y) * w + x] = inside(x + 0.5, y + 0.5) ? rgb(255, 255, 255) : rgb(0, 0, 0);
            int hit = 0;
            for (int j = 0; j < 16; ++j)
                for (int i = 0; i < 16; ++i)
                    hit += inside(x + (i + 0.5) / 16, y + (j + 0.5) / 16) ? 1 : 0;
            coverage[static_cast<size_t>(y) * w + x] = hit / 256.0;
        }
    return img;
}
}
