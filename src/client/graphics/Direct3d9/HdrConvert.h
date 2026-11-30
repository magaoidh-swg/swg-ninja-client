// HdrConvert.h -- the HDR output's colour arithmetic (new code, no counterpart in the original).  Part of the static library swg_d3d9_hdr, so the
// tests check the same numbers the plugin hands its convert program.
//
// The convert pass turns the frame base (what the game drew, gamma-encoded as an 8 bit back buffer holds it, or as a 16-bit float target holds it with
// hdrHighlights) into the scRGB back buffer DXVK presents (EXTENDED_SRGB_LINEAR: linear BT.709, 1.0 = 80 nits):
//     v   = clamp(c, 0, 1)                       hdrHighlights=1: max(c, 0) -- the values above 1 the scene kept
//     L   = the sRGB curve of IEC 61966-2-1:    v <= 0.04045: v / 12.92, else ((v + 0.055) / 1.055)^2.4, the power segment continued above 1
//     m   = max(L.r, L.g, L.b)                  hdrHighlights=1 and m > 1: the extended Reinhard curve (Reinhard, Stark, Shirley, Ferwerda, "Photographic
//                                              Tone Reproduction for Digital Images", SIGGRAPH 2002, equation 4) on the part above white:
//           e   = min((m - 1) / H, w)            H = peak / paperWhite - 1 (the display's headroom above paper white), w = (4.953 - 1) / H
//           m'  = 1 + H e (1 + e / w^2) / (1 + e)     m' = peak / paperWhite at the white point L = 4.953 (encoded 2.0, the content's largest value)
//           L   = L m' / m                       the largest channel rolled off, r, g, b scaled by the same factor (the hue kept)
//     out = L paperWhite / 80, alpha 1
// The shader (Direct3d9Hdr.hlsl) computes the same with the constants of shaderConstants().  No code from any other project.
#pragma once

namespace Direct3d9Hdr
{
    const double kScRgbWhiteNits = 80.0;          // scRGB 1.0 (IEC 61966-2-2)
    const double kContentMaxEncoded = 2.0;        // the white point of the roll-off: encoded 2.0

    // the sRGB curve (IEC 61966-2-1), the power segment continued above 1; v below 0 is read as 0
    double srgbToLinear(double v);
    // linear -> encoded, the inverse (for the tests)
    double linearToSrgb(double l);

    struct RollOff
    {
        bool on = false;                          // hdrHighlights and the display has headroom above paper white
        double headroom = 0.0;                    // H = peak / paperWhite - 1 (0: none)
        double white = 0.0;                       // w = (srgbToLinear(2.0) - 1) / H, in units of H
    };
    RollOff rollOffFor(double paperWhite, double peak, bool highlights);
    // m > 1 rolled off (the largest channel, linear); m <= 1 unchanged.  Without headroom everything above 1 becomes 1.
    double rollOff(double m, const RollOff &r);

    struct ConvertParameters
    {
        double paperWhite = 203.0;                // nits
        double peak = 400.0;                      // nits
        bool highlights = false;
    };
    // one pixel of the frame base (r, g, b as the target holds them) -> the scRGB back buffer's r, g, b
    void convertPixel(const double in[3], const ConvertParameters &p, double out[3]);

    // the pixel program's constants: c34 = (paperWhite / 80, H, 1 / H, w), c35 = (1 / w^2, 1 / width, 1 / height, 0)  (H = 0: c34.z = c34.w = c35.x = 0,
    // which makes the program clamp at 1)
    void shaderConstants(const ConvertParameters &p, unsigned width, unsigned height, float c34[4], float c35[4]);

    // the largest value the output can reach, in nits: peak with highlights (and headroom), paper white without -- MaxCLL of the metadata
    double maxContentLight(const ConvertParameters &p);
}
