// dxv_hdr23_math_test.cpp -- the convert pass's arithmetic (src/client/graphics/Direct3d9/HdrConvert.h), the CPU model of what the GPU
// computes.  No device.
//   anchors    the sRGB curve's published points (IEC 61966-2-1: the segment joint at 0.04045, 0.5 -> 0.21404), white at paper white 203 = scRGB 2.5375
//              (BT.2408's 203 nits), at 240 = 3.0, at 80 = 1.0; the curve and its inverse agree; the power segment continued above 1 (encoded 2.0 = 4.9538)
//   roll-off   extended Reinhard on the part above white: 1 stays 1, the white point (encoded 2.0) reaches peak / paper white exactly, strictly increasing,
//              (with more headroom than the content needs -- peak / paper white above 4.95 -- the curve stretches a little instead of compressing)
//              slope 1 at white (no kink), never above the peak, every value above the white point at the peak; no headroom (peak <= paper white): 1
//   pixel      convertPixel: hdrHighlights=0 clamps to 0 .. 1 (2.0 in = white out), negative in = 0; highlights keep the hue (the largest channel rolled
//              off, r, g, b scaled by the same factor), values within 1 unchanged by the highlights path
//   shader     the program's arithmetic of Direct3d9Hdr.hlsl evaluated in single precision with shaderConstants() (c34 / c35) equals the model within
//              relative 1e-5 over a grid of inputs, both programs, several paper white / peak pairs (the constants mean what the program reads)
//   metadata   maxContentLight: the peak with highlights and headroom, paper white otherwise
// New test code.  Not part of the product.
#include "HdrConvert.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
    int g_checks = 0, g_failures = 0;
    void check(bool ok, const char *what, double a = 0.0, double b = 0.0)
    {
        ++g_checks;
        if (ok) return;
        ++g_failures;
        std::printf("FAIL: %s (%.9g, %.9g)\n", what, a, b);
    }
    bool near(double a, double b, double relative, double absolute = 1e-9)
    {
        return std::fabs(a - b) <= std::max(absolute, relative * std::max(std::fabs(a), std::fabs(b)));
    }

    // Direct3d9Hdr.hlsl, line for line, in single precision
    void shaderPixel(const float in[3], const float c34[4], const float c35[4], bool highlights, float out[3])
    {
        float l[3];
        for (int c = 0; c < 3; ++c)
        {
            float v = highlights ? std::max(in[c], 0.0f) : std::min(std::max(in[c], 0.0f), 1.0f);
            l[c] = v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f);
        }
        float k = 1.0f;
        if (highlights)
        {
            const float m = std::max(l[0], std::max(l[1], l[2]));
            const float e = std::min((m - 1.0f) * c34[2], c34[3]);
            const float rolled = 1.0f + c34[1] * e * (1.0f + e * c35[0]) / (1.0f + e);
            k = m > 1.0f ? rolled / m : 1.0f;
        }
        for (int c = 0; c < 3; ++c)
            out[c] = l[c] * (k * c34[0]);
    }
}

int main()
{
    using namespace Direct3d9Hdr;
    std::printf("dxv_hdr23_math: the convert pass's arithmetic (HdrConvert.h)\n");

    // ---- anchors ----
    check(srgbToLinear(0.0) == 0.0 && srgbToLinear(-0.5) == 0.0, "sRGB 0 and below");
    check(near(srgbToLinear(1.0), 1.0, 1e-12), "sRGB 1", srgbToLinear(1.0), 1.0);
    check(near(srgbToLinear(0.04045), 0.04045 / 12.92, 1e-12), "the linear segment ends at 0.04045");
    check(near(srgbToLinear(0.0404501), std::pow((0.0404501 + 0.055) / 1.055, 2.4), 1e-12), "the power segment from 0.04045");
    check(near(srgbToLinear(0.5), 0.214041, 1e-5), "sRGB 0.5", srgbToLinear(0.5), 0.214041);
    check(near(srgbToLinear(2.0), 4.9538, 1e-4), "encoded 2.0 (the content's white point)", srgbToLinear(2.0), 4.9538);
    for (int i = 0; i <= 255; ++i)
    {
        const double v = i / 255.0;
        check(near(linearToSrgb(srgbToLinear(v)), v, 1e-9, 1e-12), "the inverse", linearToSrgb(srgbToLinear(v)), v);
    }
    {
        ConvertParameters p;
        double white[3] = { 1.0, 1.0, 1.0 }, out[3];
        p.paperWhite = 203.0;
        convertPixel(white, p, out);
        check(near(out[0], 2.5375, 1e-12) && out[0] == out[1] && out[1] == out[2], "white at 203 nits = scRGB 2.5375", out[0], 2.5375);
        p.paperWhite = 240.0;
        convertPixel(white, p, out);
        check(near(out[0], 3.0, 1e-12), "white at 240 nits = scRGB 3.0", out[0], 3.0);
        p.paperWhite = 80.0;
        convertPixel(white, p, out);
        check(near(out[0], 1.0, 1e-12), "white at 80 nits = scRGB 1.0", out[0], 1.0);
    }

    // ---- roll-off ----
    const double pairs[][2] = { { 240, 400 }, { 203, 1000 }, { 80, 400 }, { 300, 600 }, { 240, 241 } };
    for (const auto &pp : pairs)
    {
        const RollOff r = rollOffFor(pp[0], pp[1], true);
        const double top = pp[1] / pp[0];
        check(r.on && near(r.headroom, top - 1.0, 1e-12), "headroom = peak / paper white - 1", r.headroom, top - 1.0);
        check(rollOff(1.0, r) == 1.0 && rollOff(0.5, r) == 0.5, "within white: unchanged");
        check(near(rollOff(srgbToLinear(2.0), r), top, 1e-9), "the white point reaches the peak", rollOff(srgbToLinear(2.0), r), top);
        check(near(rollOff(50.0, r), top, 1e-9) && near(rollOff(1e6, r), top, 1e-9), "above the white point: the peak");
        double last = 1.0;
        bool increasing = true, below = true;
        for (double m = 1.0 + 1e-4; m < srgbToLinear(2.0); m += 1e-3)
        {
            const double v = rollOff(m, r);
            increasing = increasing && v > last;
            below = below && v <= top + 1e-12;
            last = v;
        }
        check(increasing, "strictly increasing up to the white point");
        check(below, "never above the peak");
        const double slope = (rollOff(1.0 + 1e-7, r) - 1.0) / 1e-7;
        check(near(slope, 1.0, 1e-4), "slope 1 at white (no kink)", slope, 1.0);
    }
    {
        const RollOff none = rollOffFor(400, 400, true), lower = rollOffFor(400, 300, true);
        check(none.on && none.headroom == 0.0 && rollOff(2.0, none) == 1.0 && rollOff(0.7, none) == 0.7, "no headroom: clamped at white");
        check(lower.headroom == 0.0 && rollOff(3.0, lower) == 1.0, "a peak below paper white: clamped at white");
        check(!rollOffFor(240, 400, false).on, "no highlights: no roll-off");
    }

    // ---- pixel ----
    {
        ConvertParameters sdr;
        sdr.paperWhite = 240.0;
        sdr.peak = 400.0;
        ConvertParameters hl = sdr;
        hl.highlights = true;
        double in[3] = { 2.0, 0.5, -1.0 }, out[3];
        convertPixel(in, sdr, out);
        check(near(out[0], 3.0, 1e-12) && near(out[1], 0.214041 * 3.0, 1e-5) && out[2] == 0.0, "hdrHighlights=0: clamped to 0 .. 1", out[0], out[1]);
        double crystal[3] = { 1.4, 0.6, 1.1 };
        convertPixel(crystal, hl, out);
        const double l0 = srgbToLinear(1.4), l1 = srgbToLinear(0.6), l2 = srgbToLinear(1.1);
        check(near(out[1] / out[0], l1 / l0, 1e-12) && near(out[2] / out[0], l2 / l0, 1e-12), "highlights keep the ratios of r, g, b (the hue)");
        check(out[0] <= 400.0 / 80.0 + 1e-12 && out[0] > 3.0, "the largest channel between white and the peak", out[0], 5.0);
        double within[3] = { 0.9, 0.3, 0.05 }, a[3], b[3];
        convertPixel(within, sdr, a);
        convertPixel(within, hl, b);
        check(a[0] == b[0] && a[1] == b[1] && a[2] == b[2], "within 0 .. 1 the highlights path equals the plain one");
    }

    // ---- shader ----
    {
        const double settings[][2] = { { 240, 400 }, { 203, 1000 }, { 203, 203 }, { 300, 600 } };
        double worst = 0.0;
        for (const auto &s : settings)
            for (int hl = 0; hl < 2; ++hl)
            {
                ConvertParameters p;
                p.paperWhite = s[0];
                p.peak = s[1];
                p.highlights = hl != 0;
                float c34[4], c35[4];
                shaderConstants(p, 640, 480, c34, c35);
                check(near(c35[1], 1.0 / 640.0, 1e-7) && near(c35[2], 1.0 / 480.0, 1e-7), "c35.yz: 1 / size");
                for (int i = -2; i <= 600; ++i)
                {
                    const double v = i / 200.0;              // -0.01 .. 3.0
                    const double in[3] = { v, v * 0.5, 1.0 - v * 0.25 };
                    double model[3];
                    convertPixel(in, p, model);
                    const float fin[3] = { static_cast<float>(in[0]), static_cast<float>(in[1]), static_cast<float>(in[2]) };
                    float gpu[3];
                    shaderPixel(fin, c34, c35, p.highlights, gpu);
                    for (int c = 0; c < 3; ++c)
                    {
                        const double d = std::fabs(gpu[c] - model[c]) / std::max(1e-3, std::fabs(model[c]));
                        worst = std::max(worst, d);
                    }
                }
            }
        std::printf("  the program's arithmetic with shaderConstants against the model: largest relative difference %.3g\n", worst);
        check(worst < 1e-5, "the program's arithmetic equals the model (relative 1e-5)", worst, 1e-5);
    }

    // ---- metadata ----
    {
        ConvertParameters p;
        p.paperWhite = 240.0;
        p.peak = 400.0;
        check(maxContentLight(p) == 240.0, "MaxCLL without highlights: paper white");
        p.highlights = true;
        check(maxContentLight(p) == 400.0, "MaxCLL with highlights: the peak");
        p.peak = 200.0;
        check(maxContentLight(p) == 240.0, "MaxCLL without headroom: paper white");
    }

    std::printf("dxv_hdr23_math: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
